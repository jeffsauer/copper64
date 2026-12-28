#include <pulse/simple.h>
#include <pulse/error.h>
#include <stddef.h>


void *audio_open(int rate) {
    pa_sample_spec ss = { PA_SAMPLE_S16LE, (unsigned)rate, 1 };
    pa_buffer_attr attr = { 88200, 17640, 17640, 17640 };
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
