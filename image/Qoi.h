/**
 * Jingga
 *
 * @copyright 2021, Dominic Szablewski - https://phoboslab.org
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_IMAGE_QOI_H
#define COMS_IMAGE_QOI_H

#include "../stdlib/Stdlib.h"
#include "Image.cpp"

#define QOI_OP_INDEX 0b00000000
#define QOI_OP_DIFF 0b01000000
#define QOI_OP_LUMA 0b10000000
#define QOI_OP_RUN 0b11000000

// These definitions are important and impact how large our run can be:
// Run has 6 free bits -> 2^6 = 64
// However, the first bit is used to indicate RGB or RGBA -> 64 - 2^1 = 62
#define QOI_OP_RGB 0b11111110
#define QOI_OP_RGBA 0b11111111

#define QOI_MASK_2 0b11000000

// Header of a qoi file: magic number, width, height, channels, color space
#define QOI_FILE_HEADER_SIZE 14

static const CONSTEXPR byte qoi_padding[8] = {0,0,0,0,0,0,0,1};

/**
 * Position of a color in the index table: (r * 3 + g * 5 + b * 7 + a * 11) % 64
 *
 * This only needs one multiplication instead of four. The channels are spread 16 bits apart (r, b at 0, 16 and
 * g, a at 32, 48) and the factors are placed so that all four products end up in the top byte. The other products stay below bit 53
 * (max. (7 + 5 + 11) * 255 << 40) -> no carry into the top byte.
 *
 * @param uint32 px Color, r = lowest 8 bits (value, independent of the byte order in memory: SWAP_ENDIAN_LITTLE(v4_byte::val))
 *
 * @return int32 Index position (0 - 63)
 */
FORCE_INLINE
int32 qoi_hash(uint32 px) NO_EXCEPT
{
    const uint64 spread = (px & 0x00FF00FFU) | ((uint64) (px & 0xFF00FF00U) << 24);

    return (int32) ((spread * 0x0300070005000B00ULL) >> 56) & (64 - 1);
}

/**
 * Byte wise addition (each byte wraps around on its own, no carry into the next byte)
 *
 * @param uint32 a Value
 * @param uint32 b Value
 *
 * @return uint32 a + b per byte
 */
FORCE_INLINE
uint32 qoi_add_bytes(uint32 a, uint32 b) NO_EXCEPT
{
    return ((a & 0x7F7F7F7FU) + (b & 0x7F7F7F7FU)) ^ ((a ^ b) & 0x80808080U);
}

/**
 * Color delta (r, g, b bytes, little endian) of a QOI_OP_DIFF chunk
 *
 * @param byte b1 Chunk
 *
 * @return uint32 Delta for qoi_add_bytes()
 */
FORCE_INLINE
uint32 qoi_diff_delta(byte b1) NO_EXCEPT
{
    return (uint32) (byte) (((b1 >> 4) & 0x03) - 2)
        | ((uint32) (byte) (((b1 >> 2) & 0x03) - 2) << 8)
        | ((uint32) (byte) ((b1 & 0x03) - 2) << 16);
}

int32 qoi_encode(const Image* const image, byte* data) NO_EXCEPT
{
    const byte* const start = data;

    v4_byte px_prev = {0, 0, 0, 255};
	v4_byte px = px_prev;

	const int32 channels = (image->image_settings & IMAGE_SETTING_CHANNEL_COUNT);

	const int32 px_len = image->width * image->height * channels;
	const int32 px_end = px_len - channels;

	v4_byte index[64];
	memset(index, 0, sizeof(index));

	ASSERT_STRICT(MODULO_2((uintptr_t) image->pixels, 4) == 0);

    int32 run = 0;
	for (int32 px_pos = 0; px_pos < px_len; px_pos += channels) {
		if (channels == 4) LIKELY {
			// Memory order: px.r = first byte (independent of the endianness)
			px.val = *((uint32 *) (image->pixels + px_pos));
		} else {
			px.r = image->pixels[px_pos + 0];
			px.g = image->pixels[px_pos + 1];
			px.b = image->pixels[px_pos + 2];
		}

		if (px.val == px_prev.val) {
			++run;
			if (run == 62 || px_pos == px_end) {
				*data++ = (byte) (QOI_OP_RUN | (run - 1));
				run = 0;
			}
		} else {
			if (run > 0) {
				*data++ = (byte) (QOI_OP_RUN | (run - 1));
				run = 0;
			}

			const int32 index_pos = qoi_hash(SWAP_ENDIAN_LITTLE(px.val));
			if (index[index_pos].val == px.val) {
				*data++ = (byte) (QOI_OP_INDEX | index_pos);
			} else {
				index[index_pos] = px;

				if (px.a == px_prev.a) {
					// int8, not char: char is unsigned on ARM (gcc/clang on Linux) -> the differences have to be signed
					int8 vr = px.r - px_prev.r;
					int8 vg = px.g - px_prev.g;
					int8 vb = px.b - px_prev.b;

					int8 vg_r = vr - vg;
					int8 vg_b = vb - vg;

					if (vr > -3 && vr < 2
						&& vg > -3 && vg < 2
						&& vb > -3 && vb < 2
					) {
						*data++ = QOI_OP_DIFF | (vr + 2) << 4 | (vg + 2) << 2 | (vb + 2);
					} else if (vg_r > -9 && vg_r < 8
						&& vg > -33 && vg < 32
						&& vg_b > -9 && vg_b < 8
					) {
						*data++ = QOI_OP_LUMA | (vg + 32);
						*data++ = (vg_r + 8) << 4 | (vg_b + 8);
					} else {
						*data++ = QOI_OP_RGB;
						*data++ = px.r;
						*data++ = px.g;
						*data++ = px.b;
					}
				} else {
					*data++ = QOI_OP_RGBA;
					*data++ = px.r;
					*data++ = px.g;
					*data++ = px.b;
					*data++ = px.a;
				}
			}
		}

		px_prev = px;
	}

	for (int i = 0; i < (int)sizeof(qoi_padding); ++i) {
		*data++ = qoi_padding[i];
	}

	return (int32) (data - start);
}

/**
 * Max. size of the output of qoi_file_encode()
 *
 * @param uint32 width  Width
 * @param uint32 height Height
 *
 * @return size_t
 */
FORCE_INLINE CONSTEXPR
size_t qoi_file_encode_size(uint32 width, uint32 height) NO_EXCEPT
{
    // An opaque pixel needs at most 4 bytes (QOI_OP_RGB)
    return QOI_FILE_HEADER_SIZE + (size_t) width * height * 4 + sizeof(qoi_padding);
}

/**
 * Creates a qoi file (8 bit rgb, the alpha channel is dropped) that can be opened by image viewers
 *
 * @param Image*    image   Image with 4 channels (1 byte each, 4 byte aligned), IMAGE_SETTING_PIXEL_BGR +
 *                          IMAGE_SETTING_BOTTOM_TO_TOP are supported.
 *                          The pixels are converted in place (opaque rgba, first row = top)
 * @param byte*     data    Output (qoi_file_encode_size() bytes)
 *
 * @return size_t Size of the file, 0 if the image is empty or has a different pixel format
 */
inline
size_t qoi_file_encode(Image* const __restrict image, byte* const __restrict data) NO_EXCEPT
{
    if (!image->width || !image->height
        || (image->image_settings & IMAGE_SETTING_CHANNEL_COUNT) != 4
        || (image->image_settings & IMAGE_SETTING_CHANNEL_4_SIZE)
    ) {
        return 0;
    }

    if (image->image_settings & IMAGE_SETTING_BOTTOM_TO_TOP) {
        image_flip_vertical(image);
    }

    // The alpha channel of a rendered frame is undefined, a changing alpha would also need more memory per pixel
    const bool bgr = (image->image_settings & IMAGE_SETTING_PIXEL_BGR) != 0;
    const size_t pixel_count = (size_t) image->width * image->height;
    uint32* const pixels = (uint32 *) image->pixels;
    for (size_t i = 0; i < pixel_count; ++i) {
        uint32 px = SWAP_ENDIAN_LITTLE(pixels[i]);
        if (bgr) {
            px = (px & 0x0000FF00U) | ((px >> 16) & 0xFFU) | ((px & 0xFFU) << 16);
        }

        px |= 0xFF000000U;
        pixels[i] = SWAP_ENDIAN_LITTLE(px);
    }

    image->image_settings &= (byte) ~(IMAGE_SETTING_PIXEL_BGR | IMAGE_SETTING_BOTTOM_TO_TOP);

    const uint32 width = SWAP_ENDIAN_BIG(image->width);
    const uint32 height = SWAP_ENDIAN_BIG(image->height);
    memcpy(data, "qoif", 4);
    memcpy(data + 4, &width, sizeof(width));
    memcpy(data + 8, &height, sizeof(height));

    // Channels (rgb) + color space (0 = srgb)
    data[12] = 3;
    data[13] = 0;

    return QOI_FILE_HEADER_SIZE + (size_t) qoi_encode(image, data + QOI_FILE_HEADER_SIZE);
}

/**
 * Decodes a QOI stream into image->pixels
 *
 * The image settings (channels) + size have to be set, the pixel memory has to be large enough (4 byte aligned).
 * A damaged/truncated stream never reads past data + size or writes past the pixels,
 * the pixels without data get the last color.
 *
 * The current color stays in a register as uint32 (r = lowest 8 bits, built from the single bytes -> independent of
 * the endianness), the channel changes are byte wise additions.
 * Only the 4 channel output converts it into the memory order (SWAP_ENDIAN_LITTLE(), no-op on little endian).
 *
 * @param const byte*   data    Encoded data (without image header)
 * @param int32         size    Size of the encoded data incl. the padding
 * @param Image*        image   Image (output: pixels)
 *
 * @return int32 Read bytes (without padding), -1 if the data ended before all pixels were decoded
 */
inline
int32 qoi_decode(const byte* const data, int32 size, Image* const image) NO_EXCEPT
{
	LOG_3("[INFO] QOI decode image");
	const int32 channels = (image->image_settings & IMAGE_SETTING_CHANNEL_COUNT);
	ASSERT_TRUE(channels == 3 || channels == 4);
	ASSERT_STRICT(MODULO_2((uintptr_t) image->pixels, 4) == 0);

	uint32 px = 0xFF000000U;

	uint32 index[64];
	memset(index, 0, sizeof(index));

	// A chunk is at most 5 bytes, the padding is 8 bytes
	// -> only the start of a chunk needs a bounds check, the rest of the chunk is still inside the data
	const int32 chunks_len = size - (int32) sizeof(qoi_padding);
	int32 p = 0;

	const int32 pixel_count = image->width * image->height;
	uint32* const out4 = (uint32 *) image->pixels;
	byte* const out3 = image->pixels;
	int32 i = 0;

	while (i < pixel_count && p < chunks_len) {
		const byte b1 = data[p++];

		if (b1 < QOI_OP_RUN) LIKELY {
			if (b1 < QOI_OP_DIFF) {
				// The index already contains px at this position -> no index update
				px = index[b1];
			} else {
				if (b1 < QOI_OP_LUMA) {
					px = qoi_add_bytes(px, qoi_diff_delta(b1));
				} else {
					const byte b2 = data[p++];
					const byte vg = (byte) ((b1 & 0x3f) - 32);
					const uint32 delta = (uint32) (byte) (vg - 8 + (b2 >> 4))
						| ((uint32) vg << 8)
						| ((uint32) (byte) (vg - 8 + (b2 & 0x0f)) << 16);

					px = qoi_add_bytes(px, delta);
				}

				index[qoi_hash(px)] = px;
			}
		} else if (b1 == QOI_OP_RGB) {
			px = (px & 0xFF000000U) | data[p] | ((uint32) data[p + 1] << 8) | ((uint32) data[p + 2] << 16);
			p += 3;
			index[qoi_hash(px)] = px;
		} else if (b1 == QOI_OP_RGBA) {
			px = data[p] | ((uint32) data[p + 1] << 8) | ((uint32) data[p + 2] << 16) | ((uint32) data[p + 3] << 24);
			p += 4;
			index[qoi_hash(px)] = px;
		} else {
			// Run (the remaining 2 run lengths are RGB + RGBA), a damaged stream must not write past the pixels
			index[qoi_hash(px)] = px;

			const int32 count = oms_min((b1 & 0x3f) + 1, pixel_count - i);
			if (channels == 4) LIKELY {
				const uint32 px_memory = SWAP_ENDIAN_LITTLE(px);
				for (int32 j = 0; j < count; ++j) {
					out4[i + j] = px_memory;
				}
			} else {
				for (int32 j = 0; j < count; ++j) {
					byte* const out = out3 + (i + j) * 3;
					out[0] = (byte) px;
					out[1] = (byte) (px >> 8);
					out[2] = (byte) (px >> 16);
				}
			}

			i += count;

			continue;
		}

		if (channels == 4) LIKELY {
			out4[i] = SWAP_ENDIAN_LITTLE(px);
		} else {
			byte* const out = out3 + i * 3;
			out[0] = (byte) px;
			out[1] = (byte) (px >> 8);
			out[2] = (byte) (px >> 16);
		}

		++i;
	}

	if (i == pixel_count) LIKELY {
		return p;
	}

	// Truncated data: the remaining pixels get the last color
	for (; i < pixel_count; ++i) {
		if (channels == 4) {
			out4[i] = SWAP_ENDIAN_LITTLE(px);
		} else {
			byte* const out = out3 + i * 3;
			out[0] = (byte) px;
			out[1] = (byte) (px >> 8);
			out[2] = (byte) (px >> 16);
		}
	}

	return -1;
}

#endif