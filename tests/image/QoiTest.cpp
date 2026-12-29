#include "../TestFramework.h"
#include "../../image/Qoi.h"
#include "../../image/Image.cpp"
#include "../../system/FileUtils.cpp"

#define STB_IMAGE_IMPLEMENTATION 1
#include "../../../EngineDependencies/image/stb_image.h"

#ifndef QOI_TEST_IMAGE
    // Relative to the repository root (the test scripts run the tests from there)
    #define QOI_TEST_IMAGE "tests/image/test_src.png"
#endif

static void test_qoi() {
    TEST_TRUE(file_exists(QOI_TEST_IMAGE));

    int w = 0;
    int h = 0;
    int n = 0;

    unsigned char* data = stbi_load(QOI_TEST_IMAGE, &w, &h, &n, 4);
    TEST_NOT_EQUALS(data, NULL);

    if (!data) {
        return;
    }

    TEST_EQUALS(w, 3);
    TEST_EQUALS(h, 3);
    TEST_EQUALS(n, 4);

    const unsigned char rgba[] = {
        0xFF, 0x00, 0x00, 0xFF,
        0x00, 0xFF, 0x00, 0xFF,
        0x00, 0x00, 0xFF, 0xFF,

        0xFF, 0xFF, 0xFF, 0x00,
        0x00, 0x00, 0x00, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF,

        0xA8, 0x2C, 0xE2, 0xFF,
        0xA8, 0x2C, 0xE2, 0xFF,
        0xA8, 0x2C, 0xE2, 0xFF
    };

    TEST_MEMORY_EQUALS(data, rgba, sizeof(rgba));

    unsigned char rgba_encoded[128];
    Image image = {
        3, // .width =
        3, // .height =
        9, // .pixel_count =
        4, // .image_settings =
        data // .pixels =
    };
    const int32 encoded_size = qoi_encode(&image, rgba_encoded);

    TEST_TRUE(encoded_size > 0);
    TEST_TRUE(encoded_size <= (int32) sizeof(rgba_encoded));

    unsigned char rgba_decoded[128];
    Image image2 = {
        3, // .width =
        3, // .height =
        9, // .pixel_count =
        4, // .image_settings =
        rgba_decoded // .pixels =
    };
    TEST_EQUALS(qoi_decode(rgba_encoded, encoded_size, &image2), encoded_size - 8);

    TEST_MEMORY_EQUALS(image2.pixels, rgba, sizeof(rgba));

    stbi_image_free(data);
}

static void test_qoi_file_encode() {
    // Bgra, bottom row first, different alpha values
    alignas(4) byte pixels[] = {
        0x01, 0x02, 0x03, 0xFF,   0x04, 0x05, 0x06, 0x00,   0x07, 0x08, 0x09, 0x80,
        0x00, 0x00, 0xFF, 0xFF,   0x00, 0xFF, 0x00, 0x10,   0xFF, 0x00, 0x00, 0xFF,
    };

    const byte expected[] = {
        0xFF, 0x00, 0x00, 0xFF,   0x00, 0xFF, 0x00, 0xFF,   0x00, 0x00, 0xFF, 0xFF,
        0x03, 0x02, 0x01, 0xFF,   0x06, 0x05, 0x04, 0xFF,   0x09, 0x08, 0x07, 0xFF,
    };

    const byte header[QOI_FILE_HEADER_SIZE] = {'q', 'o', 'i', 'f', 0, 0, 0, 3, 0, 0, 0, 2, 3, 0};

    Image image = {};
    image.width = 3;
    image.height = 2;
    image.pixel_count = 6;
    image.image_settings = IMAGE_SETTING_PIXEL_BGR | IMAGE_SETTING_BOTTOM_TO_TOP | 4;
    image.pixels = pixels;

    byte file[64];
    TEST_TRUE(qoi_file_encode_size(3, 2) <= sizeof(file));

    const size_t size = qoi_file_encode(&image, file);
    TEST_TRUE(size > QOI_FILE_HEADER_SIZE && size <= qoi_file_encode_size(3, 2));
    TEST_MEMORY_EQUALS(file, header, sizeof(header));

    alignas(4) byte decoded[sizeof(expected)];
    Image output = {};
    output.width = 3;
    output.height = 2;
    output.pixel_count = 6;
    output.image_settings = 4;
    output.pixels = decoded;

    const int32 data_size = (int32) size - QOI_FILE_HEADER_SIZE;
    TEST_EQUALS(qoi_decode(file + QOI_FILE_HEADER_SIZE, data_size, &output), data_size - 8);
    TEST_MEMORY_EQUALS(decoded, expected, sizeof(expected));

    // Only 4 channels are supported
    image.image_settings = 3;
    TEST_EQUALS(qoi_file_encode(&image, file), 0);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main QoiTest
#endif

int main() {
    TEST_INIT(10);

    TEST_RUN(test_qoi);
    TEST_RUN(test_qoi_file_encode);

    TEST_FINALIZE();

    return 0;
}
