#include <pulse/simple.h>
#include <pulse/error.h>
#include <stddef.h>
#include <stdint.h>


void *audio_open(int rate) {
    pa_sample_spec ss = { PA_SAMPLE_S16LE, (unsigned)rate, 1 };
    // All -1: the server picks a sensible (~2 s) buffer. The SID sample
    // rate is exact (fractional phase accumulator in sid.blood), so
    // production matches the 44,100 Hz sink and the buffer never fills;
    // pa_simple_write then never blocks, and gui_on's catch-up loop
    // always breaks. Fixed sizes failed: 352 bytes blocks ~26 ms per
    // write, 2940/17640 fill from the old 44,513 Hz sample rate and then
    // block forever.
    pa_buffer_attr attr = { (uint32_t)-1, (uint32_t)-1, (uint32_t)-1, (uint32_t)-1 };
    int error = 0;
    void *h = pa_simple_new(NULL, "copper64", PA_STREAM_PLAYBACK,
                            NULL, "copper64 SID", &ss, NULL, &attr, &error);
    return h;
}

int audio_write(void *h, const void *data, size_t n) {
    if (!h) return -1;
    return pa_simple_write(h, data, n, NULL) < 0 ? -1 : 0;
}

void audio_close(void *h) {
    if (h) pa_simple_free(h);
}
