/**
 * Jingga
 *
 * @copyright 2023, Dominic Szablewski - https://phoboslab.org
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_QOA_H
#define COMS_AUDIO_QOA_H

#include "../stdlib/Stdlib.h"
#include "../audio/Audio.cpp"

#define QOA_SLICE_LEN 20
#define QOA_SLICES_PER_FRAME 256
#define QOA_FRAME_LEN (QOA_SLICES_PER_FRAME * QOA_SLICE_LEN)
#define QOA_LMS_LEN 4
#define QOA_MAX_CHANNELS 8

#define QOA_FRAME_SIZE(channels, slices) (4 + QOA_LMS_LEN * 4 * (channels) + 8 * (slices) * (channels))

struct alignas(16) QoaLms {
	int32 history[QOA_LMS_LEN];
	int32 weights[QOA_LMS_LEN];
};

/*
The quant_tab provides an index into the dequant_tab for residuals in the
range of -8 .. 8. It maps this range to just 3bits and becomes less accurate at
the higher end. Note that the residual zero is identical to the lowest positive
value. This is mostly fine, since the qoa_div() function always rounds away
from zero.
*/
static const int32 qoa_quant_tab[17] = {
	7, 7, 7, 5, 5, 3, 3, 1, /* -8..-1 */
	0,                      /*  0     */
	0, 2, 2, 4, 4, 6, 6, 6  /*  1.. 8 */
};

/*
We have 16 different scalefactors. Like the quantized residuals these become
less accurate at the higher end. In theory, the highest scalefactor that we
would need to encode the highest 16bit residual is (2**16)/8 = 8192. However we
rely on the LMS filter to predict samples accurately enough that a maximum
residual of one quarter of the 16 bit range is sufficient. I.e. with the
scalefactor 2048 times the quant range of 8 we can encode residuals up to 2**14.

The scalefactor values are computed as:
scalefactor_tab[s] <- round(pow(s + 1, 2.75))
*/
static const int32 qoa_scalefactor_tab[16] = {
	1, 7, 21, 45, 84, 138, 211, 304, 421, 562, 731, 928, 1157, 1419, 1715, 2048
};


/*
The reciprocal_tab maps each of the 16 scalefactors to their rounded
reciprocals 1/scalefactor. This allows us to calculate the scaled residuals in
the encoder with just one multiplication instead of an expensive division. We
do this in .16 fixed point with integers, instead of floats.

The reciprocal_tab is computed as:
reciprocal_tab[s] <- ((1<<16) + scalefactor_tab[s] - 1) / scalefactor_tab[s]
*/
static const int32 qoa_reciprocal_tab[16] = {
	65536, 9363, 3121, 1457, 781, 475, 311, 216, 156, 117, 90, 71, 57, 47, 39, 32
};

/*
The dequant_tab maps each of the scalefactors and quantized residuals to
their unscaled & dequantized version.

Since qoa_div rounds away from the zero, the smallest entries are mapped to 3/4
instead of 1. The dequant_tab assumes the following dequantized values for each
of the quant_tab indices and is computed as:
float dqt[8] = {0.75, -0.75, 2.5, -2.5, 4.5, -4.5, 7, -7};
dequant_tab[s][q] <- round_ties_away_from_zero(scalefactor_tab[s] * dqt[q])

The rounding employed here is "to nearest, ties away from zero",  i.e. positive
and negative values are treated symmetrically.
*/
static const int32 qoa_dequant_tab[16][8] = {
	{   1,    -1,    3,    -3,    5,    -5,     7,     -7},
	{   5,    -5,   18,   -18,   32,   -32,    49,    -49},
	{  16,   -16,   53,   -53,   95,   -95,   147,   -147},
	{  34,   -34,  113,  -113,  203,  -203,   315,   -315},
	{  63,   -63,  210,  -210,  378,  -378,   588,   -588},
	{ 104,  -104,  345,  -345,  621,  -621,   966,   -966},
	{ 158,  -158,  528,  -528,  950,  -950,  1477,  -1477},
	{ 228,  -228,  760,  -760, 1368, -1368,  2128,  -2128},
	{ 316,  -316, 1053, -1053, 1895, -1895,  2947,  -2947},
	{ 422,  -422, 1405, -1405, 2529, -2529,  3934,  -3934},
	{ 548,  -548, 1828, -1828, 3290, -3290,  5117,  -5117},
	{ 696,  -696, 2320, -2320, 4176, -4176,  6496,  -6496},
	{ 868,  -868, 2893, -2893, 5207, -5207,  8099,  -8099},
	{1064, -1064, 3548, -3548, 6386, -6386,  9933,  -9933},
	{1286, -1286, 4288, -4288, 7718, -7718, 12005, -12005},
	{1536, -1536, 5120, -5120, 9216, -9216, 14336, -14336},
};


/*
The Least Mean Squares Filter is the heart of QOA. It predicts the next
sample based on the previous 4 reconstructed samples. It does so by continuously
adjusting 4 weights based on the residual of the previous prediction.

The next sample is predicted as the sum of (weight[i] * history[i]).

The adjustment of the weights is done with a "Sign-Sign-LMS" that adds or
subtracts the residual to each weight, based on the corresponding sample from
the history. This, surprisingly, is sufficient to get worthwhile predictions.

This is all done with fixed point integers. Hence the right-shifts when updating
the weights and calculating the prediction.
*/
// Vectorizing these 4 taps (SSE4.1) was measured slower: the per sample dependency chain + register transfers
// cost more than the 4 multiply-adds. The decoder uses faster variants, see qoa_decode_frame()
CONSTEXPR static inline
int32 qoa_lms_predict(const QoaLms* lms)
{
	int64 prediction = 0;
	for (int32 i = 0; i < QOA_LMS_LEN; ++i) {
		prediction += (int64) lms->weights[i] * (int64) lms->history[i];
	}

	return (int32) (prediction >> 13);
}

// Every weight is adjusted once based on the history before the shift (QOA reference)
static inline
void qoa_lms_update(QoaLms* lms, int32 sample, int32 residual) {
	int32 delta = residual >> 4;

	for (int32 i = 0; i < QOA_LMS_LEN; ++i) {
		lms->weights[i] += lms->history[i] < 0 ? -delta : delta;
	}

	for (int32 i = 0; i < QOA_LMS_LEN - 1; ++i) {
        lms->history[i] = lms->history[i + 1];
	}

	lms->history[QOA_LMS_LEN - 1] = sample;
}

/*
qoa_div() implements a rounding division, but avoids rounding to zero for
small numbers. E.g. 0.1 will be rounded to 1. Note that 0 itself still
returns as 0, which is handled in the qoa_quant_tab[].
qoa_div() takes an index into the .16 fixed point qoa_reciprocal_tab as an
argument, so it can do the division with a cheaper integer multiplication.
*/
CONSTEXPR static inline
int32 qoa_div(int32 v, int32 scalefactor) {
	const int64 reciprocal = qoa_reciprocal_tab[scalefactor];
	int32 n = (int32) (((int64) v * reciprocal + (1 << 15)) >> 16);

    /* round away from 0 */
	n = n + ((v > 0) - (v < 0)) - ((n > 0) - (n < 0));

	return n;
}

CONSTEXPR static inline
int32 qoa_clamp(int32 v, int32 min, int32 max) {
	if (v < min) { return min; }
	if (v > max) { return max; }
	return v;
}

/*
This specialized clamp function for the signed 16 bit range improves decode
performance quite a bit. The extra if() statement works nicely with the CPUs
branch prediction as this branch is rarely taken.
*/
CONSTEXPR static inline
int32 qoa_clamp_s16(int32 v) {
	if ((uint32) (v + 32768) > 65535) {
		if (v < -32768) { return -32768; }
		if (v >  32767) { return  32767; }
	}

	return v;
}

static inline
uint32 qoa_encode_frame(const int16* __restrict sample_data, uint32 channels, uint32 frame_samples, QoaLms* __restrict lms, byte* __restrict bytes)
{
    byte* start = bytes;

	int32 prev_scalefactor[QOA_MAX_CHANNELS] = {};

	// Write the frame header
    *((uint32 *) bytes) = SWAP_ENDIAN_LITTLE(frame_samples);
    bytes += sizeof(frame_samples);

    // @performance SIMDable
	for (uint32 c = 0; c < channels; ++c) {
		// Write the current LMS state
		uint64 history = 0;
		uint64 weights = 0;
		for (int32 i = 0; i < QOA_LMS_LEN; ++i) {
			history = (history << 16) | (lms[c].history[i] & 0xffff);
			weights = (weights << 16) | (lms[c].weights[i] & 0xffff);
		}

        *((uint64 *) bytes) = SWAP_ENDIAN_LITTLE(history);
        bytes += sizeof(history);

        *((uint64 *) bytes) = SWAP_ENDIAN_LITTLE(weights);
        bytes += sizeof(weights);
	}

	/*
    We encode all samples with the channels interleaved on a slice level.
	E.g. for stereo: (ch-0, slice 0), (ch 1, slice 0), (ch 0, slice 1), ...
    */
	for (uint32 sample_index = 0; sample_index < frame_samples; sample_index += QOA_SLICE_LEN) {
		QoaLms best_lms = {};

        // @performance SIMDable
		for (uint32 c = 0; c < channels; ++c) {
			int32 slice_len = qoa_clamp(QOA_SLICE_LEN, 0, frame_samples - sample_index);
			int32 slice_start = sample_index * channels + c;
			int32 slice_end = (sample_index + slice_len) * channels + c;

			/*
            Brute for search for the best scalefactor. Just go through all
			16 scalefactors, encode all samples for the current slice and
			meassure the total squared error.
            */
			uint64 best_rank = UINT64_MAX;
			uint64 best_slice = 0;
			int32 best_scalefactor = 0;

			for (int32 sfi = 0; sfi < 16; ++sfi) {
				/*
                There is a strong correlation between the scalefactors of
				neighboring slices. As an optimization, start testing
				the best scalefactor of the previous slice first.
                */
				int32 scalefactor = (sfi + prev_scalefactor[c]) % 16;

				/*
                We have to reset the LMS state to the last known good one
				before trying each scalefactor, as each pass updates the LMS
				state when encoding.
                */
				QoaLms lms_temp = lms[c];
				uint64 slice = scalefactor;
				uint64 current_rank = 0;

				for (int32 si = slice_start; si < slice_end; si += channels) {
					int32 sample = sample_data[si];
					int32 predicted = qoa_lms_predict(&lms_temp);

					int32 residual = sample - predicted;
					int32 scaled = qoa_div(residual, scalefactor);
					int32 clamped = qoa_clamp(scaled, -8, 8);
					int32 quantized = qoa_quant_tab[clamped + 8];
					int32 dequantized = qoa_dequant_tab[scalefactor][quantized];
					int32 reconstructed = qoa_clamp_s16(predicted + dequantized);

					/*
                    If the weights have grown too large, we introduce a penalty
					here. This prevents pops/clicks in certain problem cases
                    */
					int32 weights_penalty = ((
						lms_temp.weights[0] * lms_temp.weights[0]
						+ lms_temp.weights[1] * lms_temp.weights[1]
						+ lms_temp.weights[2] * lms_temp.weights[2]
						+ lms_temp.weights[3] * lms_temp.weights[3]
					) >> 18) - 0x8ff;

					if (weights_penalty < 0) {
						weights_penalty = 0;
					}

					int64 error = (sample - reconstructed);
					uint64 error_sq = error * error;

					current_rank += error_sq + weights_penalty * weights_penalty;
					if (current_rank > best_rank) {
						break;
					}

					qoa_lms_update(&lms_temp, reconstructed, dequantized);
					slice = (slice << 3) | quantized;
				}

				if (current_rank < best_rank) {
					best_rank = current_rank;
					best_slice = slice;
					best_lms = lms_temp;
					best_scalefactor = scalefactor;
				}
			}

			prev_scalefactor[c] = best_scalefactor;

			lms[c] = best_lms;

			/*
            If this slice was shorter than QOA_SLICE_LEN, we have to left-
			shift all encoded data, to ensure the rightmost bits are the empty
			ones. This should only happen in the last frame of a file as all
			slices are completely filled otherwise.
            */
			best_slice <<= (QOA_SLICE_LEN - slice_len) * 3;

            *((uint64 *) bytes) = SWAP_ENDIAN_LITTLE(best_slice);
            bytes += sizeof(best_slice);
		}
	}

	return (uint32) (bytes - start);
}

uint32 qoa_encode(const Audio* audio, byte* data) {
    const byte* start = data;

	/* Calculate the encoded size and allocate */
    uint32 sample_count = audio->size / (audio->channels * audio->bloc_size);
	// uint32 num_frames = (sample_count + QOA_FRAME_LEN - 1) / QOA_FRAME_LEN;
	//uint32 num_slices = (sample_count + QOA_SLICE_LEN - 1) / QOA_SLICE_LEN;

    QoaLms lms[QOA_MAX_CHANNELS];
    for (int32 i = 0; i < audio->channels; ++i) {
        /*
        Set the initial LMS weights to {0, 0, -1, 2}. This helps with the
        prediction of the first few ms of a file.
        */
        lms[i].weights[0] = 0;
        lms[i].weights[1] = 0;
        lms[i].weights[2] = -(1 << 13);
        lms[i].weights[3] = (1 << 14);

        // Explicitly set the history samples to 0, as we might have some garbage in there.
        memset(lms[i].history, 0, QOA_LMS_LEN * sizeof(int32));
    }

	// Go through all frames
	int32 frame_samples = QOA_FRAME_LEN;

	for (uint32 sample_index = 0; sample_index < sample_count; sample_index += frame_samples) {
		frame_samples = qoa_clamp(QOA_FRAME_LEN, 0, sample_count - sample_index);
		data += qoa_encode_frame(
            (int16 *) (audio->data + sample_index * audio->channels * audio->bloc_size),
            audio->channels, frame_samples, lms, data
        );
	}

	return (uint32) (data - start);
}

// Scalar: every channel, the LMS state is kept in local variables during a slice
static inline
const byte* qoa_decode_slices(
    const byte* __restrict bytes, uint32 channels, uint32 frame_samples,
    QoaLms* __restrict lms, int16* __restrict sample_data
) NO_EXCEPT
{
	for (uint32 sample_index = 0; sample_index < frame_samples; sample_index += QOA_SLICE_LEN) {
		const uint32 slice_len = (uint32) qoa_clamp(QOA_SLICE_LEN, 0, frame_samples - sample_index);

		for (uint32 c = 0; c < channels; ++c) {
			uint64 slice = SWAP_ENDIAN_LITTLE(*((uint64 *) bytes));
            bytes += sizeof(slice);

			const int32* const dequant_tab = qoa_dequant_tab[(slice >> 60) & 0xf];
			slice <<= 4;

			int32 h0 = lms[c].history[0];
			int32 h1 = lms[c].history[1];
			int32 h2 = lms[c].history[2];
			int32 h3 = lms[c].history[3];

			int32 w0 = lms[c].weights[0];
			int32 w1 = lms[c].weights[1];
			int32 w2 = lms[c].weights[2];
			int32 w3 = lms[c].weights[3];

			int16* const out = sample_data + sample_index * channels + c;
			for (uint32 j = 0; j < slice_len; ++j) {
				// qoa_lms_predict()
				const int32 predicted = (int32) ((
					(int64) w0 * h0 + (int64) w1 * h1 + (int64) w2 * h2 + (int64) w3 * h3
				) >> 13);

				const int32 dequantized = dequant_tab[(slice >> 61) & 0x7];
				slice <<= 3;

				const int32 reconstructed = qoa_clamp_s16(predicted + dequantized);
				out[j * channels] = (int16) reconstructed;

				// qoa_lms_update()
				const int32 delta = dequantized >> 4;
				w0 += h0 < 0 ? -delta : delta;
				w1 += h1 < 0 ? -delta : delta;
				w2 += h2 < 0 ? -delta : delta;
				w3 += h3 < 0 ? -delta : delta;

				h0 = h1;
				h1 = h2;
				h2 = h3;
				h3 = reconstructed;
			}

			lms[c].history[0] = h0;
			lms[c].history[1] = h1;
			lms[c].history[2] = h2;
			lms[c].history[3] = h3;

			lms[c].weights[0] = w0;
			lms[c].weights[1] = w1;
			lms[c].weights[2] = w2;
			lms[c].weights[3] = w3;
		}
	}

	return bytes;
}

#ifdef __SSE4_2__
// SSE, stereo: one register per channel, one chain step decodes both channels (same algorithm as the AVX2 version)
static inline
const byte* qoa_decode_slices_stereo_4(
    const byte* __restrict bytes, uint32 frame_samples,
    QoaLms* __restrict lms, int16* __restrict sample_data
) NO_EXCEPT
{
	__m128i history0 = _mm_load_si128((const __m128i *) lms[0].history);
	__m128i history1 = _mm_load_si128((const __m128i *) lms[1].history);
	__m128i weights0 = _mm_load_si128((const __m128i *) lms[0].weights);
	__m128i weights1 = _mm_load_si128((const __m128i *) lms[1].weights);

	int32 dequantized_values[QOA_SLICE_LEN][2];

	for (uint32 sample_index = 0; sample_index < frame_samples; sample_index += QOA_SLICE_LEN) {
		uint64 slice0 = SWAP_ENDIAN_LITTLE(*((uint64 *) bytes));
		uint64 slice1 = SWAP_ENDIAN_LITTLE(*((uint64 *) (bytes + sizeof(uint64))));
		bytes += 2 * sizeof(uint64);

		const int32* const dequant_tab0 = qoa_dequant_tab[(slice0 >> 60) & 0xf];
		const int32* const dequant_tab1 = qoa_dequant_tab[(slice1 >> 60) & 0xf];
		slice0 <<= 4;
		slice1 <<= 4;

		const uint32 slice_len = (uint32) qoa_clamp(QOA_SLICE_LEN, 0, frame_samples - sample_index);

		// The dequantized residuals don't depend on the LMS chain
		for (uint32 j = 0; j < slice_len; ++j) {
			dequantized_values[j][0] = dequant_tab0[(slice0 >> 61) & 0x7];
			dequantized_values[j][1] = dequant_tab1[(slice1 >> 61) & 0x7];
			slice0 <<= 3;
			slice1 <<= 3;
		}

		int16* const out = sample_data + sample_index * 2;
		for (uint32 j = 0; j < slice_len; ++j) {
			// qoa_lms_predict(): int64 sum of the 4 products per channel
			const __m128i products0 = _mm_add_epi64(
				_mm_mul_epi32(weights0, history0), _mm_mul_epi32(_mm_srli_epi64(weights0, 32), _mm_srli_epi64(history0, 32))
			);
			const __m128i products1 = _mm_add_epi64(
				_mm_mul_epi32(weights1, history1), _mm_mul_epi32(_mm_srli_epi64(weights1, 32), _mm_srli_epi64(history1, 32))
			);
			const __m128i sums = _mm_add_epi64(_mm_unpacklo_epi64(products0, products1), _mm_unpackhi_epi64(products0, products1));

			// Lane 0 = channel 0, lane 1 = channel 1: the low 32 bit of (sum >> 13) = (int32) (sum >> 13)
			const __m128i predicted = _mm_shuffle_epi32(_mm_srli_epi64(sums, 13), _MM_SHUFFLE(2, 0, 2, 0));
			const __m128i dequantized = _mm_loadl_epi64((const __m128i *) dequantized_values[j]);

			// qoa_clamp_s16() = saturating narrowing, both channels with one store
			const __m128i sum = _mm_add_epi32(predicted, dequantized);
			const __m128i output = _mm_packs_epi32(sum, sum);
			*((int32 *) (out + j * 2)) = _mm_cvtsi128_si32(output);

			// Lane 0 = new sample of channel 0, lane 1 = channel 1
			const __m128i reconstructed = _mm_cvtepi16_epi32(output);

			// qoa_lms_update(): weights += history < 0 ? -delta : delta, history shifted by one + new sample
			const __m128i delta = _mm_srai_epi32(dequantized, 4);
			const __m128i delta0 = _mm_shuffle_epi32(delta, _MM_SHUFFLE(0, 0, 0, 0));
			const __m128i delta1 = _mm_shuffle_epi32(delta, _MM_SHUFFLE(1, 1, 1, 1));
			const __m128i sign0 = _mm_srai_epi32(history0, 31);
			const __m128i sign1 = _mm_srai_epi32(history1, 31);
			weights0 = _mm_add_epi32(weights0, _mm_sub_epi32(_mm_xor_si128(delta0, sign0), sign0));
			weights1 = _mm_add_epi32(weights1, _mm_sub_epi32(_mm_xor_si128(delta1, sign1), sign1));

			history0 = _mm_alignr_epi8(reconstructed, history0, 4);
			history1 = _mm_alignr_epi8(_mm_shuffle_epi32(reconstructed, _MM_SHUFFLE(1, 1, 1, 1)), history1, 4);
		}
	}

	_mm_store_si128((__m128i *) lms[0].history, history0);
	_mm_store_si128((__m128i *) lms[1].history, history1);
	_mm_store_si128((__m128i *) lms[0].weights, weights0);
	_mm_store_si128((__m128i *) lms[1].weights, weights1);

	return bytes;
}
#endif

#ifdef __AVX2__
// AVX2, stereo: lanes 0-3 = channel 0, lanes 4-7 = channel 1 -> one chain step decodes both channels
// 64 bit products like qoa_lms_predict() (vpmuldq also has a shorter latency than vpmulld)
static inline
const byte* qoa_decode_slices_stereo(
    const byte* __restrict bytes, uint32 frame_samples,
    QoaLms* __restrict lms, int16* __restrict sample_data
) NO_EXCEPT
{
	__m256i history = _mm256_set_m128i(_mm_load_si128((const __m128i *) lms[1].history), _mm_load_si128((const __m128i *) lms[0].history));
	__m256i weights = _mm256_set_m128i(_mm_load_si128((const __m128i *) lms[1].weights), _mm_load_si128((const __m128i *) lms[0].weights));

	const __m256i s16_min = _mm256_set1_epi32(-32768);
	const __m256i s16_max = _mm256_set1_epi32(32767);

	// Dequantized value of channel 0 into lanes 0-3, channel 1 into lanes 4-7
	const __m256i broadcast_index = _mm256_set_epi32(1, 1, 1, 1, 0, 0, 0, 0);

	// Lane 0 (channel 0) + lane 4 (channel 1) next to each other for the interleaved output
	const __m256i output_index = _mm256_set_epi32(0, 0, 0, 0, 0, 0, 4, 0);

	alignas(8) int32 dequantized_values[QOA_SLICE_LEN][2];

	for (uint32 sample_index = 0; sample_index < frame_samples; sample_index += QOA_SLICE_LEN) {
		uint64 slice0 = SWAP_ENDIAN_LITTLE(*((uint64 *) bytes));
		uint64 slice1 = SWAP_ENDIAN_LITTLE(*((uint64 *) (bytes + sizeof(uint64))));
		bytes += 2 * sizeof(uint64);

		const int32* const dequant_tab0 = qoa_dequant_tab[(slice0 >> 60) & 0xf];
		const int32* const dequant_tab1 = qoa_dequant_tab[(slice1 >> 60) & 0xf];
		slice0 <<= 4;
		slice1 <<= 4;

		const uint32 slice_len = (uint32) qoa_clamp(QOA_SLICE_LEN, 0, frame_samples - sample_index);

		// The dequantized residuals don't depend on the LMS chain
		for (uint32 j = 0; j < slice_len; ++j) {
			dequantized_values[j][0] = dequant_tab0[(slice0 >> 61) & 0x7];
			dequantized_values[j][1] = dequant_tab1[(slice1 >> 61) & 0x7];
			slice0 <<= 3;
			slice1 <<= 3;
		}

		int16* const out = sample_data + sample_index * 2;
		for (uint32 j = 0; j < slice_len; ++j) {
			// qoa_lms_predict(): int64 sum of the 4 products per channel
			const __m256i even = _mm256_mul_epi32(weights, history);
			const __m256i odd = _mm256_mul_epi32(_mm256_srli_epi64(weights, 32), _mm256_srli_epi64(history, 32));
			__m256i predicted = _mm256_add_epi64(even, odd);
			predicted = _mm256_add_epi64(predicted, _mm256_shuffle_epi32(predicted, _MM_SHUFFLE(1, 0, 3, 2)));

			// The low 32 bit of (sum >> 13) = (int32) (sum >> 13), logical/arithmetic shift doesn't matter for them
			predicted = _mm256_srli_epi64(predicted, 13);
			predicted = _mm256_shuffle_epi32(predicted, _MM_SHUFFLE(0, 0, 0, 0));

			const __m256i dequantized = _mm256_permutevar8x32_epi32(
				_mm256_castsi128_si256(_mm_loadl_epi64((const __m128i *) dequantized_values[j])), broadcast_index
			);

			// qoa_clamp_s16()
			const __m256i reconstructed = _mm256_min_epi32(
				_mm256_max_epi32(_mm256_add_epi32(predicted, dequantized), s16_min), s16_max
			);

			// Both channels with one store
			const __m128i output = _mm_packs_epi32(
				_mm256_castsi256_si128(_mm256_permutevar8x32_epi32(reconstructed, output_index)), _mm_setzero_si128()
			);
			*((int32 *) (out + j * 2)) = _mm_cvtsi128_si32(output);

			// qoa_lms_update(): weights += history < 0 ? -delta : delta, history shifted by one + new sample
			const __m256i delta = _mm256_srai_epi32(dequantized, 4);
			const __m256i sign = _mm256_srai_epi32(history, 31);
			weights = _mm256_add_epi32(weights, _mm256_sub_epi32(_mm256_xor_si256(delta, sign), sign));
			history = _mm256_blend_epi32(_mm256_srli_si256(history, 4), reconstructed, 0x88);
		}
	}

	_mm_store_si128((__m128i *) lms[0].history, _mm256_castsi256_si128(history));
	_mm_store_si128((__m128i *) lms[1].history, _mm256_extracti128_si256(history, 1));
	_mm_store_si128((__m128i *) lms[0].weights, _mm256_castsi256_si128(weights));
	_mm_store_si128((__m128i *) lms[1].weights, _mm256_extracti128_si256(weights, 1));

	return bytes;
}
#elif defined(__ARM_NEON)
// NEON, stereo: one register per channel, one chain step decodes both channels (same algorithm as the AVX2 version)
// No SVE version: a channel has exactly QOA_LMS_LEN = 4 values = 128 bit
static inline
const byte* qoa_decode_slices_stereo(
    const byte* __restrict bytes, uint32 frame_samples,
    QoaLms* __restrict lms, int16* __restrict sample_data
) NO_EXCEPT
{
	int32x4_t history0 = vld1q_s32(lms[0].history);
	int32x4_t history1 = vld1q_s32(lms[1].history);
	int32x4_t weights0 = vld1q_s32(lms[0].weights);
	int32x4_t weights1 = vld1q_s32(lms[1].weights);

	int32 dequantized_values[QOA_SLICE_LEN][2];

	for (uint32 sample_index = 0; sample_index < frame_samples; sample_index += QOA_SLICE_LEN) {
		uint64 slice0 = SWAP_ENDIAN_LITTLE(*((uint64 *) bytes));
		uint64 slice1 = SWAP_ENDIAN_LITTLE(*((uint64 *) (bytes + sizeof(uint64))));
		bytes += 2 * sizeof(uint64);

		const int32* const dequant_tab0 = qoa_dequant_tab[(slice0 >> 60) & 0xf];
		const int32* const dequant_tab1 = qoa_dequant_tab[(slice1 >> 60) & 0xf];
		slice0 <<= 4;
		slice1 <<= 4;

		const uint32 slice_len = (uint32) qoa_clamp(QOA_SLICE_LEN, 0, frame_samples - sample_index);

		// The dequantized residuals don't depend on the LMS chain
		for (uint32 j = 0; j < slice_len; ++j) {
			dequantized_values[j][0] = dequant_tab0[(slice0 >> 61) & 0x7];
			dequantized_values[j][1] = dequant_tab1[(slice1 >> 61) & 0x7];
			slice0 <<= 3;
			slice1 <<= 3;
		}

		int16* const out = sample_data + sample_index * 2;
		for (uint32 j = 0; j < slice_len; ++j) {
			// qoa_lms_predict(): int64 sum of the 4 products per channel
			const int64x2_t products0 = vmlal_high_s32(vmull_s32(vget_low_s32(weights0), vget_low_s32(history0)), weights0, history0);
			const int64x2_t products1 = vmlal_high_s32(vmull_s32(vget_low_s32(weights1), vget_low_s32(history1)), weights1, history1);

			// Lane 0 = channel 0, lane 1 = channel 1: (int32) (sum >> 13)
			const int32x2_t predicted = vshrn_n_s64(vpaddq_s64(products0, products1), 13);
			const int32x2_t dequantized = vld1_s32(dequantized_values[j]);

			// qoa_clamp_s16() = saturating narrowing, both channels with one store
			const int32x2_t sum = vadd_s32(predicted, dequantized);
			const int16x4_t output = vqmovn_s32(vcombine_s32(sum, sum));
			vst1_lane_s32((int32 *) (out + j * 2), vreinterpret_s32_s16(output), 0);
			const int32x4_t reconstructed = vmovl_s16(output);

			// qoa_lms_update(): weights += history < 0 ? -delta : delta, history shifted by one + new sample
			const int32x2_t delta = vshr_n_s32(dequantized, 4);
			const int32x4_t delta0 = vdupq_lane_s32(delta, 0);
			const int32x4_t delta1 = vdupq_lane_s32(delta, 1);
			const int32x4_t sign0 = vshrq_n_s32(history0, 31);
			const int32x4_t sign1 = vshrq_n_s32(history1, 31);
			weights0 = vaddq_s32(weights0, vsubq_s32(veorq_s32(delta0, sign0), sign0));
			weights1 = vaddq_s32(weights1, vsubq_s32(veorq_s32(delta1, sign1), sign1));

			history0 = vextq_s32(history0, reconstructed, 1);
			history1 = vextq_s32(history1, vdupq_laneq_s32(reconstructed, 1), 1);
		}
	}

	vst1q_s32(lms[0].history, history0);
	vst1q_s32(lms[1].history, history1);
	vst1q_s32(lms[0].weights, weights0);
	vst1q_s32(lms[1].weights, weights1);

	return bytes;
}
#endif

// @param steps Runtime SIMD step size from cpu_info_simd_step_size(), the AVX2 path requires >= 8, the SSE/NEON path >= 4
static inline
uint32 qoa_decode_frame(
    const byte* __restrict bytes, uint32 channels,
    QoaLms* __restrict lms, int16* __restrict sample_data,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    const byte* const start = bytes;

	// Read and verify the frame header
    uint32 frame_samples = SWAP_ENDIAN_LITTLE(*((uint32 *) bytes));
    bytes += sizeof(frame_samples);

	// Read the LMS state: 4 x 2 bytes history, 4 x 2 bytes weights per channel
	for (uint32 c = 0; c < channels; ++c) {
		uint64 history = SWAP_ENDIAN_LITTLE(*((uint64 *) bytes));
        bytes += sizeof(history);

		uint64 weights = SWAP_ENDIAN_LITTLE(*((uint64 *) bytes));
        bytes += sizeof(weights);

		for (int32 i = 0; i < QOA_LMS_LEN; ++i) {
			lms[c].history[i] = ((int16) (history >> 48));
			history <<= 16;

			lms[c].weights[i] = ((int16) (weights >> 48));
			weights <<= 16;
		}
	}

	// Decode all slices for all channels in this frame
	#ifdef __AVX2__
		if (steps >= 8 && channels == 2) {
			bytes = qoa_decode_slices_stereo(bytes, frame_samples, lms, sample_data);

			return (uint32) (bytes - start);
		}
	#elif defined(__ARM_NEON)
		if (steps >= 4 && channels == 2) {
			bytes = qoa_decode_slices_stereo(bytes, frame_samples, lms, sample_data);

			return (uint32) (bytes - start);
		}
	#endif

	#ifdef __SSE4_2__
		if (steps >= 4 && channels == 2) {
			bytes = qoa_decode_slices_stereo_4(bytes, frame_samples, lms, sample_data);

			return (uint32) (bytes - start);
		}
	#endif

	bytes = qoa_decode_slices(bytes, channels, frame_samples, lms, sample_data);

	return (uint32) (bytes - start);
}

/**
 * Size of a QOA frame in the encoded data
 *
 * All frames except the last one have QOA_FRAME_LEN samples per channel -> the same size,
 * frame k of a sound starts at k * qoa_frame_size(channels, QOA_FRAME_LEN)
 *
 * @param uint32 channels       Channels
 * @param uint32 frame_samples  Samples per channel in the frame
 *
 * @return uint32 Bytes
 */
CONSTEXPR FORCE_INLINE
uint32 qoa_frame_size(uint32 channels, uint32 frame_samples) NO_EXCEPT
{
    return QOA_FRAME_SIZE(channels, (frame_samples + QOA_SLICE_LEN - 1) / QOA_SLICE_LEN);
}

/**
 * Decodes the whole frames of encoded QOA data (a sound or a part of it that starts at a frame)
 *
 * Every frame stores its own LMS state -> any frame can be decoded on its own (chunked/streamed loading).
 * A frame that is incomplete in data or doesn't fit into out ends the decoding.
 *
 * @param const byte*   data        Encoded frames
 * @param uint32        data_size   Size of the encoded data
 * @param uint32        channels    Channels
 * @param byte*         out         Decoded int16 samples (interleaved)
 * @param uint32        out_size    Size of out in bytes
 * @param int32         steps       Runtime SIMD step size from cpu_info_simd_step_size(), 1 = scalar
 *
 * @return uint32 Decoded bytes
 */
static inline
uint32 qoa_decode_frames(
    const byte* __restrict data, uint32 data_size, uint32 channels,
    byte* __restrict out, uint32 out_size, int32 steps
) NO_EXCEPT
{
    uint32 p = 0;
    uint32 written = 0;

    // Overwritten by every frame header
    QoaLms lms[QOA_MAX_CHANNELS];

    const uint32 limit = 4 + QOA_LMS_LEN * 4 * channels;

    // p is the position in the compressed data -> it must be bound by data_size
    // The output must be bound by out_size, otherwise we write past the audio data
    while (data_size - p >= limit && written < out_size) {
        ASSERT_TRUE(MODULO_2(p, 4) == 0);

        uint32 frame_samples;
        memcpy(&frame_samples, data + p, sizeof(frame_samples));
        SWAP_ENDIAN_LITTLE_SELF(frame_samples);

        const uint32 out_bytes = frame_samples * channels * sizeof(int16);
        if (frame_samples == 0
            || frame_samples > QOA_FRAME_LEN
            || out_bytes > out_size - written
            || qoa_frame_size(channels, frame_samples) > data_size - p
        ) {
            // Corrupt/truncated data or the asset was encoded with different audio settings
            break;
        }

        p += qoa_decode_frame(data + p, channels, lms, (int16 *) (out + written), steps);
        written += out_bytes;
    }

    return written;
}

// @param data_size Size of the compressed data (NOT the uncompressed audio->size)
// @param steps     Runtime SIMD step size from cpu_info_simd_step_size(), 1 = scalar
inline
uint32 qoa_decode(const byte* data, Audio* audio, uint32 data_size, int32 steps) NO_EXCEPT
{
    LOG_3("[INFO] QOA decode audio");

    return qoa_decode_frames(data, data_size, audio->channels, audio->data, audio->size, steps);
}

#endif
