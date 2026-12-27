#include "../TestFramework.h"
#include "../../image/Png.h"

// The uber test already gets stb_image.h incl. the implementation from QoiTest.cpp
#ifndef UBER_TEST
    #define STB_IMAGE_IMPLEMENTATION 1
    #include "../../../EngineDependencies/image/stb_image.h"
#endif

static void test_png_encode() {
    // Bgra, bottom row first
    alignas(4) byte pixels[] = {
        0x01, 0x02, 0x03, 0xFF,   0x04, 0x05, 0x06, 0x00,   0x07, 0x08, 0x09, 0xFF,
        0x00, 0x00, 0xFF, 0xFF,   0x00, 0xFF, 0x00, 0xFF,   0xFF, 0x00, 0x00, 0xFF,
    };

    const byte expected[] = {
        0xFF, 0x00, 0x00,   0x00, 0xFF, 0x00,   0x00, 0x00, 0xFF,
        0x03, 0x02, 0x01,   0x06, 0x05, 0x04,   0x09, 0x08, 0x07,
    };

    Image image = {};
    image.width = 3;
    image.height = 2;
    image.pixel_count = 6;
    image.image_settings = IMAGE_SETTING_PIXEL_BGR | IMAGE_SETTING_BOTTOM_TO_TOP | 4;
    image.pixels = pixels;

    byte file[256];
    const size_t size = png_encode(&image, file);
    TEST_EQUALS(size, png_encode_size(3, 2));

    int w = 0;
    int h = 0;
    int n = 0;
    unsigned char* data = stbi_load_from_memory(file, (int) size, &w, &h, &n, 0);
    TEST_NOT_EQUALS(data, NULL);

    if (!data) {
        return;
    }

    TEST_EQUALS(w, 3);
    TEST_EQUALS(h, 2);
    TEST_EQUALS(n, 3);
    TEST_MEMORY_EQUALS(data, expected, sizeof(expected));

    stbi_image_free(data);
}

static void test_png_encode_invalid() {
    alignas(4) byte pixels[4] = {};
    byte file[256];

    Image image = {};
    image.pixels = pixels;
    image.image_settings = 4;
    TEST_EQUALS(png_encode(&image, file), 0);

    // A row has to fit into one deflate block
    image.width = 21845;
    image.height = 1;
    TEST_EQUALS(png_encode(&image, file), 0);

    image.width = 1;
    image.image_settings = 1;
    TEST_EQUALS(png_encode(&image, file), 0);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main PngTest
#endif

int main() {
    TEST_INIT(20);

    TEST_RUN(test_png_encode);
    TEST_RUN(test_png_encode_invalid);

    TEST_FINALIZE();

    return 0;
}
