#include "../../stdlib/Stdlib.h"
#include "../TestFramework.h"
#include "../../video/Ivf.h"
#include "../../video/VideoFrameRing.h"

// 1920x1080, AV1, 30000 / 1001 frames per second
static const byte VIDEO_TEST_HEADER[IVF_HEADER_SIZE] = {
    'D', 'K', 'I', 'F', 0, 0, 32, 0,
    'A', 'V', '0', '1', 0x80, 0x07, 0x38, 0x04,
    0x30, 0x75, 0, 0, 0xE9, 0x03, 0, 0,
};

static void test_ivf_header() {
    IvfHeader header;
    TEST_TRUE(ivf_header_from_data(VIDEO_TEST_HEADER, &header));
    TEST_EQUALS(header.codec, IVF_FOURCC('A', 'V', '0', '1'));
    TEST_EQUALS(header.header_size, 32);
    TEST_EQUALS(header.width, 1920);
    TEST_EQUALS(header.height, 1080);

    // Frame 30 is shown after 1.001 seconds
    TEST_EQUALS(ivf_time_mu(&header, 0), 0);
    TEST_EQUALS(ivf_time_mu(&header, 30), 1001000);

    // Other file
    byte data[IVF_HEADER_SIZE];
    memcpy(data, VIDEO_TEST_HEADER, sizeof(data));
    data[0] = 'R';
    TEST_FALSE(ivf_header_from_data(data, &header));

    // The time can't be calculated without a time base
    memcpy(data, VIDEO_TEST_HEADER, sizeof(data));
    memset(&data[16], 0, 4);
    TEST_FALSE(ivf_header_from_data(data, &header));
}

static void test_ivf_frame_header() {
    const byte data[IVF_FRAME_HEADER_SIZE] = {0x10, 0x20, 0, 0, 5, 0, 0, 0, 1, 0, 0, 0};

    IvfFrameHeader frame;
    ivf_frame_header_from_data(data, &frame);
    TEST_EQUALS(frame.size, 0x2010);
    TEST_TRUE(frame.time == (1ULL << 32) + 5);
}

// Decodes frames with a distance of 10 ms until the ring is full
static int32 video_test_fill(VideoFrameRing* const ring) {
    int32 count = 0;
    int32 slot;
    while ((slot = video_ring_slot_free(ring)) >= 0) {
        ring->frames[slot].time = (uint64) ring->write * 10000;
        video_ring_publish(ring);
        ++count;
    }

    return count;
}

static void test_video_ring() {
    VideoFrameRing ring = {};
    uint32 number = 0;

    TEST_TRUE(video_ring_frame_due(&ring, 0, &number) == NULL);

    TEST_EQUALS(video_test_fill(&ring), VIDEO_FRAME_RING_SIZE);

    // The first frame is also shown before the start
    TEST_TRUE(video_ring_frame_due(&ring, -5000, &number) == &ring.frames[0]);
    TEST_EQUALS(number, 0);

    // The shown frame stays, no slot is free
    TEST_TRUE(video_ring_frame_due(&ring, 9999, &number) == &ring.frames[0]);
    TEST_EQUALS(video_ring_slot_free(&ring), -1);

    TEST_TRUE(video_ring_frame_due(&ring, 10000, &number) == &ring.frames[1]);
    TEST_EQUALS(number, 1);
    TEST_EQUALS(video_ring_slot_free(&ring), 0);

    // Late: frames 2 - 4 are skipped, their slots are free again
    TEST_TRUE(video_ring_frame_due(&ring, 55000, &number) == &ring.frames[5]);
    TEST_EQUALS(number, 5);
    TEST_EQUALS(video_test_fill(&ring), 5);

    // The decoder is too slow: the newest frame is shown
    video_ring_frame_due(&ring, 1000000, &number);
    TEST_EQUALS(number, 12);
}

static void test_video_plane_size() {
    TEST_EQUALS(video_plane_size(1920, 0), 1920);
    TEST_EQUALS(video_plane_size(1920, 1), 960);
    TEST_EQUALS(video_plane_size(1081, 2), 541);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main VideoVideoTest
#endif

int main() {
    TEST_INIT(64);

    TEST_RUN(test_ivf_header);
    TEST_RUN(test_ivf_frame_header);
    TEST_RUN(test_video_ring);
    TEST_RUN(test_video_plane_size);

    TEST_FINALIZE();

    return 0;
}
