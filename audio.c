#include <pulse/simple.h>
#include <pulse/error.h>
#include <stddef.h>


void *audio_open(int rate) {
    pa_sample_spec ss = { PA_SAMPLE_S16LE, (unsigned)rate, 1 };
    // maxlength 1 s (a 0 maxlength left a zero-length PipeWire buffer and
    // silent output). tlength/prebuf/minreq must exceed one frame's drain
    // (~1488 bytes) or pa_simple_write blocks until the sink consumes the
    // buffer (~26 ms per write at 352 bytes), so gui_on's catch-up loop
    // (frame_ns 16.7 ms) never breaks and ui.run never reads input. But
    // they must stay small: at 17640 (200 ms) a full buffer makes every
    // write block 200 ms, and the catch-up loop writes 12 frames per
    // block, keeping the buffer full forever. 2940 bytes (33 ms) is just
    // over one frame's drain: worst block ~40 ms, and the loop catches up.
    pa_buffer_attr attr = { 88200, 2940, 2940, 2940 };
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
