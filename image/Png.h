/**
 * Jingga
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 *
 * png: https://www.w3.org/TR/2003/REC-PNG-20031110/
 * png: https://www.w3.org/TR/PNG-Chunks.html
 * zlib: https://www.ietf.org/rfc/rfc1950.txt
 * deflate: https://www.ietf.org/rfc/rfc1951.txt
 */
#ifndef COMS_IMAGE_PNG_H
#define COMS_IMAGE_PNG_H

#include "../stdlib/Stdlib.h"
#include "../utils/BitUtils.h"
#include "../hash/Crc.h"
#include "../system/FileUtils.h"
#include "Image.h"

// Packed header size
#define PNG_HEADER_SIZE 8

struct PngHeader {
    uint8 signature[8];
};

/*
The following table describes the chunk layout.
Please note that we do NOT support most of this

Critical chunks (order is defined):

    Name  Multiple  Ordering constraints
    IHDR    No      Must be first
    PLTE    No      Before IDAT (optional)
    IDAT    Yes     Multiple IDATs must be consecutive
    IEND    No      Must be last

Ancillary chunks (order is not defined):

    Name  Multiple  Ordering constraints
    cHRM    No      Before PLTE and IDAT
    gAMA    No      Before PLTE and IDAT
    iCCP    No      Before PLTE and IDAT
    sBIT    No      Before PLTE and IDAT
    sRGB    No      Before PLTE and IDAT
    bKGD    No      After PLTE, before IDAT
    hIST    No      After PLTE, before IDAT
    tRNS    No      After PLTE, before IDAT
    pHYs    No      Before IDAT
    sPLT    Yes     Before IDAT
    tIME    No      None
    iTXt    Yes     None
    tEXt    Yes     None
    zTXt    Yes     None
*/
#define PNG_CHUNK_SIZE_MIN 12

struct PngChunk {
    uint32 length;
    uint32 type;
    // +data here, can be 0
    uint32 crc;
};

// Special chunk
#define PNG_IHDR_SIZE 25
struct PngIHDR {
    uint32 length;
    uint32 type;
    uint32 width;
    uint32 height;
    uint8 bit_depth;
    uint8 color_type;
    uint8 compression;
    uint8 filter;
    uint8 interlace;
    uint32 crc;
};

struct PngIDATHeader {
    uint8 zlib_method_flag;
    uint8 add_flag;
};

struct Png {
    PngHeader header;
    PngIHDR ihdr;

    // Encoded pixel data
    uint8* pixels; // WARNING: This is not the owner of the data. The owner is the FileBody

    uint32 size;
    uint8* data; // WARNING: This is not the owner of the data. The owner is the FileBody
};

void generate_default_png_references(const FileBody* file, Png* png)
{
    png->size = (uint32) file->size;
    png->data = file->content;

    if (png->size < PNG_IHDR_SIZE + PNG_HEADER_SIZE) {
        // This shouldn't happen
        ASSERT_THROW();
        return;
    }

    // The first chunk MUST be IHDR -> we handle it here
    static_assert(PNG_HEADER_SIZE + PNG_IHDR_SIZE == 33);
    memcpy(png, file->content, PNG_HEADER_SIZE + PNG_IHDR_SIZE);

    SWAP_ENDIAN_BIG_SELF(png->ihdr.length);
    SWAP_ENDIAN_BIG_SELF(png->ihdr.type);
    SWAP_ENDIAN_BIG_SELF(png->ihdr.width);
    SWAP_ENDIAN_BIG_SELF(png->ihdr.height);
    SWAP_ENDIAN_BIG_SELF(png->ihdr.crc);
}

bool image_header_png_generate(const FileBody* src_data, Image* image)
{
    // @performance We are generating the struct and then filling the data.
    //      There is some asignment/copy overhead
    Png src = {};
    generate_default_png_references(src_data, &src);

    // @todo Support color_type == 3
    if (src.ihdr.bit_depth != 8
        || (src.ihdr.color_type != 6 && src.ihdr.color_type != 2)
        || src.ihdr.compression != 0
        || src.ihdr.filter != 0
        || src.ihdr.interlace != 0
    ) {
        // We don't support this type of png (see comment below)
        ASSERT_THROW();

        /*
        Color   Allowed     Interpretation
        Type    Bit Depths

        0       1,2,4,8,16  Each pixel is a grayscale sample.
        2       8,16        Each pixel is an R,G,B triple.
        3       1,2,4,8     Each pixel is a palette index, a PLTE chunk must appear.
        4       8,16        Each pixel is a grayscale sample, followed by an alpha sample.
        6       8,16        Each pixel is an R,G,B triple, followed by an alpha sample.
        */

        return false;
    }

    image->width = src.ihdr.width;
    image->height = src.ihdr.height;
    image->pixel_count = image->width * image->height;

    uint32 bytes_per_pixel;
    if (src.ihdr.color_type == 6) {
        bytes_per_pixel = 4;
    } else if (src.ihdr.color_type == 2) {
        bytes_per_pixel = 3;
    } else if (src.ihdr.color_type == 3) {
        bytes_per_pixel = 1;
    } else {
        return false;
    }

    image->image_settings |= bytes_per_pixel;

    return true;
}

// Bytes in front of the pixels of a row: header of a deflate block (5) + filter type (1)
#define PNG_ENCODE_ROW_OVERHEAD 6

// Max. bytes of an uncompressed deflate block
#define PNG_ENCODE_BLOCK_MAX 65535

/**
 * Size of the output of png_encode()
 *
 * @param uint32 width  Image width
 * @param uint32 height Image height
 *
 * @return size_t
 */
CONSTEXPR inline
size_t png_encode_size(uint32 width, uint32 height) NO_EXCEPT
{
    // IDAT = 2 bytes zlib header + rows + adler32, IEND has no data
    return PNG_HEADER_SIZE
        + PNG_IHDR_SIZE
        + PNG_CHUNK_SIZE_MIN + 2 + ((size_t) width * 3 + PNG_ENCODE_ROW_OVERHEAD) * height + sizeof(uint32)
        + PNG_CHUNK_SIZE_MIN;
}

static inline
byte* png_uint32_write(byte* const data, uint32 value) NO_EXCEPT
{
    data[0] = (byte) (value >> 24);
    data[1] = (byte) (value >> 16);
    data[2] = (byte) (value >> 8);
    data[3] = (byte) value;

    return data + sizeof(value);
}

// Appends the crc of a chunk, it covers the type + data (everything except the length)
static inline
byte* png_chunk_end(const byte* const chunk, byte* const end) NO_EXCEPT
{
    const byte* const type = chunk + sizeof(uint32);

    return png_uint32_write(end, crc32_software_u8_table_update(0xFFFFFFFF, type, (size_t) (end - type)) ^ 0xFFFFFFFF);
}

/**
 * Creates a png file (8 bit rgb, the alpha channel is dropped)
 *
 * The pixels are stored without compression (one deflate block per row). This is fast enough for the main loop
 * (e.g. a screenshot), but the files are as large as a bitmap.
 *
 * @param const Image*  image   Image with 3 or 4 channels (1 byte each), IMAGE_SETTING_PIXEL_BGR + IMAGE_SETTING_BOTTOM_TO_TOP
 *                              are supported
 * @param byte*         data    Output (png_encode_size() bytes)
 *
 * @return size_t Size of the file, 0 if the image is empty, too wide or has a different pixel format
 */
inline
size_t png_encode(const Image* const __restrict image, byte* __restrict data) NO_EXCEPT
{
    const uint32 channels = image->image_settings & IMAGE_SETTING_CHANNEL_COUNT;
    const size_t row_size = (size_t) image->width * 3 + 1;

    if (!image->width || !image->height
        || row_size > PNG_ENCODE_BLOCK_MAX
        || (channels != 3 && channels != 4)
        || (image->image_settings & IMAGE_SETTING_CHANNEL_4_SIZE)
    ) {
        return 0;
    }

    const byte* const start = data;

    static const byte signature[PNG_HEADER_SIZE] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    memcpy(data, signature, sizeof(signature));
    data += sizeof(signature);

    // 8 bit per channel, color type 2 (rgb), default compression + filter method, no interlacing
    static const byte format[] = {8, 2, 0, 0, 0};
    byte* chunk = data;
    data = png_uint32_write(data, PNG_IHDR_SIZE - PNG_CHUNK_SIZE_MIN);
    memcpy(data, "IHDR", 4);
    data = png_uint32_write(data + 4, image->width);
    data = png_uint32_write(data, image->height);
    memcpy(data, format, sizeof(format));
    data = png_chunk_end(chunk, data + sizeof(format));

    chunk = data;
    data = png_uint32_write(
        data,
        (uint32) (2 + ((size_t) image->width * 3 + PNG_ENCODE_ROW_OVERHEAD) * image->height + sizeof(uint32))
    );
    memcpy(data, "IDAT", 4);
    data += 4;

    // zlib header: deflate, 32k window, no dictionary
    *data++ = 0x78;
    *data++ = 0x01;

    const bool bgr = (image->image_settings & IMAGE_SETTING_PIXEL_BGR) != 0;
    const bool bottom_up = (image->image_settings & IMAGE_SETTING_BOTTOM_TO_TOP) != 0;
    const int32 red = bgr ? 2 : 0;
    const int32 blue = bgr ? 0 : 2;

    // Both parts of the adler32 checksum of the uncompressed data
    uint32 sum1 = 1;
    uint32 sum2 = 0;

    for (uint32 y = 0; y < image->height; ++y) {
        // Uncompressed block: last block flag, size + inverted size (little endian)
        *data++ = y + 1 == image->height ? 1 : 0;
        *data++ = (byte) row_size;
        *data++ = (byte) (row_size >> 8);
        *data++ = (byte) ~row_size;
        *data++ = (byte) (~row_size >> 8);

        const byte* const row = data;

        // Filter type 0 = the pixels are stored as they are
        *data++ = 0;

        const uint32 source_row = bottom_up ? image->height - 1 - y : y;
        const byte* pixel = image->pixels + (size_t) source_row * image->width * channels;
        for (uint32 x = 0; x < image->width; ++x) {
            data[0] = pixel[red];
            data[1] = pixel[1];
            data[2] = pixel[blue];
            data += 3;
            pixel += channels;
        }

        // The sums can't overflow within 5552 bytes -> the slow modulo is only needed once per section
        for (const byte* pos = row; pos < data;) {
            const byte* const section_end = pos + oms_min((size_t) (data - pos), (size_t) 5552);
            for (; pos < section_end; ++pos) {
                sum1 += *pos;
                sum2 += sum1;
            }

            sum1 %= 65521;
            sum2 %= 65521;
        }
    }

    data = png_uint32_write(data, (sum2 << 16) | sum1);
    data = png_chunk_end(chunk, data);

    chunk = data;
    data = png_uint32_write(data, 0);
    memcpy(data, "IEND", 4);
    data = png_chunk_end(chunk, data + 4);

    return (size_t) (data - start);
}

#endif