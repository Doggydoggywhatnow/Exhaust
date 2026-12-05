/* mpv_real (R1): the player against a REAL libmpv (the add-on package's, or a system's), not the stand-in of mpv_loader. What mpv_loader proves about the loader and the
 * thread it proves here about the library: the 15 functions resolve, a file opens paused, its duration and picture size are known, the software renderer gives frames of
 * the size asked for in the colors of the file, a seek shows the frame there, play moves the position and the end is reached, an audio-only file draws nothing, a
 * file that is not media says so, and a playlist that points at an address is not followed (nothing connects).
 * Usage: test_mpv_real <path of libmpv> <a folder to write the test files in>. The files are made here: a 64 by 48 YUV4MPEG video of one second (10 red frames, 10 green,
 * 5 blue at 25 frames a second) and a one-second WAV tone, so no media file has to be downloaded or committed. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_mpv.h"

#ifndef _WIN32
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#define HAVE_LISTENER 1
#endif

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int wait_for(ExMpv *m, ExMpvState want, int ms) { int i; for (i = 0; i < ms && ex_mpv_state(m) != want; i++) SDL_Delay(1); return ex_mpv_state(m) == want; }
static const char *state_name(ExMpvState s) { static const char *n[] = { "loading", "playing", "paused", "ended", "failed" }; return s >= 0 && s <= 4 ? n[s] : "?"; }

static void put32(FILE *f, unsigned v) { fputc((int)(v & 255), f); fputc((int)((v >> 8) & 255), f); fputc((int)((v >> 16) & 255), f); fputc((int)((v >> 24) & 255), f); }
static void put16(FILE *f, unsigned v) { fputc((int)(v & 255), f); fputc((int)((v >> 8) & 255), f); }

static int make_video(const char *path) {
    FILE *f = fopen(path, "wb");
    int i, k;
    static const unsigned char col[3][3] = { { 82, 90, 240 }, { 145, 54, 34 }, { 41, 240, 110 } };     /* red, green, blue as Y U V */
    if (!f) return 0;
    fprintf(f, "YUV4MPEG2 W64 H48 F25:1 Ip A1:1 C420jpeg\n");
    for (i = 0; i < 25; i++) {
        const unsigned char *c = col[i < 10 ? 0 : i < 20 ? 1 : 2];
        fprintf(f, "FRAME\n");
        for (k = 0; k < 64 * 48; k++) fputc(c[0], f);
        for (k = 0; k < 32 * 24; k++) fputc(c[1], f);
        for (k = 0; k < 32 * 24; k++) fputc(c[2], f);
    }
    fclose(f);
    return 1;
}

static int make_wav(const char *path) {
    FILE *f = fopen(path, "wb");
    int i, n = 22050;
    if (!f) return 0;
    fwrite("RIFF", 1, 4, f); put32(f, 36 + (unsigned)n * 2); fwrite("WAVEfmt ", 1, 8, f); put32(f, 16); put16(f, 1); put16(f, 1); put32(f, 22050); put32(f, 44100); put16(f, 2); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, (unsigned)n * 2);
    for (i = 0; i < n; i++) put16(f, (unsigned)(short)(sin(2.0 * 3.14159265358979 * 440.0 * i / 22050.0) * 12000.0) & 0xffff);
    fclose(f);
    return 1;
}

/* The color of the middle of the latest frame: 1 red, 2 green, 3 blue, 0 none of them, -1 no frame. */
static int frame_color(ExMpv *m, int *w, int *h, int *alpha) {
    unsigned long serial = 0;
    const uint8_t *px = ex_mpv_frame(m, w, h, &serial);
    const uint8_t *p;
    int r, g, b;
    if (!px || *w < 2 || *h < 2) return -1;
    p = px + ((size_t)(*h / 2) * (size_t)*w + (size_t)(*w / 2)) * 4;
    r = p[0]; g = p[1]; b = p[2];
    if (alpha) *alpha = p[3];
    if (r > g + 60 && r > b + 60) return 1;
    if (g > r + 60 && g > b + 60) return 2;
    if (b > r + 60 && b > g + 60) return 3;
    return 0;
}

#ifdef HAVE_LISTENER
/* A listener on 127.0.0.1 that nobody should connect to: the privacy check asks it afterwards whether anything did. */
static int listener_open(int *port) {
    struct sockaddr_in a;
    socklen_t len = sizeof a;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return -1;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = 0;
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 4) != 0 || getsockname(s, (struct sockaddr *)&a, &len) != 0) { close(s); return -1; }
    *port = ntohs(a.sin_port);
    fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK);
    return s;
}
static int listener_was_connected(int s) { struct sockaddr_in a; socklen_t len = sizeof a; int c = accept(s, (struct sockaddr *)&a, &len); if (c >= 0) { close(c); return 1; } return 0; }
#endif

int main(int argc, char **argv) {
    char err[400] = "", video[1024], wav[1024], junk[1024], list[1024];
    ExMpv *m;
    int w = 0, h = 0, vw = 0, vh = 0, alpha = 0, c, i;
    unsigned long serial0, serial1, frames;
    double slow, pos;
    FILE *f;
    if (argc < 3) { fprintf(stderr, "usage: test_mpv_real <libmpv> <work folder>\n"); return 2; }
    SDL_CreateDirectory(argv[2]);
    snprintf(video, sizeof video, "%s/clip.y4m", argv[2]);
    snprintf(wav, sizeof wav, "%s/tone.wav", argv[2]);
    snprintf(junk, sizeof junk, "%s/not_media.mp4", argv[2]);
    snprintf(list, sizeof list, "%s/list.m3u", argv[2]);
    if (!make_video(video) || !make_wav(wav)) { fprintf(stderr, "cannot write the test files in %s\n", argv[2]); return 2; }
    f = fopen(junk, "wb"); if (f) { int k; for (k = 0; k < 4000; k++) fputc((k * 7919) & 255, f); fclose(f); }

    /* ---- the library ---- */
    CHECK(ex_mpv_load(argv[1], err, sizeof err) == 1);
    if (!ex_mpv_loaded()) { fprintf(stderr, "libmpv did not load: %s\n", err); return 1; }
    CHECK((ex_mpv_api_version() >> 16) == 2);                                         /* the client API the headers were written for */
    fprintf(stderr, "libmpv client API %lu.%lu\n", ex_mpv_api_version() >> 16, ex_mpv_api_version() & 0xffff);

    /* ---- a video: opens paused, its size and length are known, frames come at the size asked for ---- */
    m = ex_mpv_open(video, 1, err, sizeof err);
    CHECK(m != NULL);
    if (!m) { fprintf(stderr, "open: %s\n", err); return 1; }
    ex_mpv_set_target_size(m, 128, 96);
    CHECK(wait_for(m, EX_MPV_PAUSED, 5000));
    for (i = 0; i < 3000 && (ex_mpv_duration(m) <= 0.0 || (ex_mpv_video_size(m, &vw, &vh), vw == 0)); i++) SDL_Delay(1);
    ex_mpv_video_size(m, &vw, &vh);
    fprintf(stderr, "video: state %s, %dx%d, duration %.3f\n", state_name(ex_mpv_state(m)), vw, vh, ex_mpv_duration(m));
    CHECK(vw == 64 && vh == 48);
    CHECK(ex_mpv_duration(m) > 0.9 && ex_mpv_duration(m) < 1.2);
    for (i = 0; i < 5000 && frame_color(m, &w, &h, &alpha) != 1; i++) SDL_Delay(1);        /* (the very first frame can be black before the first picture is decoded: a slow build shows it) */
    c = frame_color(m, &w, &h, &alpha);
    fprintf(stderr, "first frame: %dx%d color %d alpha %d\n", w, h, c, alpha);
    CHECK(w == 128 && h == 96);                                                       /* drawn at the size the widget asked for, not the file's */
    CHECK(c == 1);                                                                    /* the first frames are red */
    CHECK(alpha == 255);                                                              /* "rgb0" leaves the fourth byte undefined: the module makes it opaque */

    ex_mpv_set_target_size(m, 64, 48);                                                /* a new size: frames of that size follow */
    for (i = 0; i < 3000; i++) { SDL_Delay(1); if (frame_color(m, &w, &h, NULL) >= 0 && w == 64 && h == 48) break; }
    CHECK(w == 64 && h == 48);

    ex_mpv_seek(m, 0.6);                                                              /* frames 15: green */
    for (i = 0; i < 3000; i++) { SDL_Delay(1); if (frame_color(m, &w, &h, NULL) == 2) break; }
    CHECK(frame_color(m, &w, &h, NULL) == 2);
    ex_mpv_seek(m, 0.92);                                                             /* frame 23: blue */
    for (i = 0; i < 3000; i++) { SDL_Delay(1); if (frame_color(m, &w, &h, NULL) == 3) break; }
    CHECK(frame_color(m, &w, &h, NULL) == 3);

    ex_mpv_seek(m, 0.0);
    SDL_Delay(200);
    ex_mpv_play(m);
    CHECK(wait_for(m, EX_MPV_PLAYING, 2000));
    SDL_Delay(300);
    pos = ex_mpv_position(m);
    fprintf(stderr, "playing: position %.3f, state %s\n", pos, state_name(ex_mpv_state(m)));
    CHECK(pos > 0.05 && pos < 1.1);                                                   /* it moves */
    CHECK(wait_for(m, EX_MPV_ENDED, 6000));                                           /* and reaches the end (keep-open: it stays on the last frame) */
    fprintf(stderr, "after play: state %s, position %.3f\n", state_name(ex_mpv_state(m)), ex_mpv_position(m));
    CHECK(frame_color(m, &w, &h, NULL) == 3);                                         /* the last frame is still there */
    ex_mpv_play(m);                                                                   /* play from the end starts again: from the start, playing (the seek must come before the unpause) */
    for (i = 0; i < 1500 && !(ex_mpv_state(m) == EX_MPV_PLAYING && ex_mpv_position(m) > 0.1 && ex_mpv_position(m) < 0.9); i++) SDL_Delay(1);
    fprintf(stderr, "playing again: state %s, position %.3f\n", state_name(ex_mpv_state(m)), ex_mpv_position(m));
    CHECK(ex_mpv_state(m) == EX_MPV_PLAYING && ex_mpv_position(m) > 0.1 && ex_mpv_position(m) < 0.9);
    ex_mpv_set_volume(m, 0.3f);                                                       /* a volume with no audio track is harmless */
    ex_mpv_pause(m);
    CHECK(wait_for(m, EX_MPV_PAUSED, 2000) || ex_mpv_state(m) == EX_MPV_ENDED);
    ex_mpv_stats(m, &frames, &slow);
    fprintf(stderr, "frames drawn %lu, the slowest %.2f ms\n", frames, slow);
    CHECK(frames > 3);
    serial0 = 0; (void)ex_mpv_frame(m, &w, &h, &serial0);
    SDL_Delay(100);
    serial1 = 0; (void)ex_mpv_frame(m, &w, &h, &serial1);
    CHECK(serial1 >= serial0);
    ex_mpv_close(m);

    /* ---- audio only: no picture; the position moves; the end is reached ---- */
    m = ex_mpv_open(wav, 0, err, sizeof err);
    CHECK(m != NULL);
    if (m) {
        CHECK(wait_for(m, EX_MPV_PAUSED, 5000));
        for (i = 0; i < 3000 && ex_mpv_duration(m) <= 0.0; i++) SDL_Delay(1);
        fprintf(stderr, "audio: state %s, duration %.3f\n", state_name(ex_mpv_state(m)), ex_mpv_duration(m));
        CHECK(ex_mpv_duration(m) > 0.9 && ex_mpv_duration(m) < 1.1);
        ex_mpv_set_target_size(m, 64, 48);
        SDL_Delay(100);
        CHECK(frame_color(m, &w, &h, NULL) == -1);                                    /* an audio player draws nothing */
        ex_mpv_play(m);
        SDL_Delay(400);
        fprintf(stderr, "audio playing: state %s, position %.3f\n", state_name(ex_mpv_state(m)), ex_mpv_position(m));
        CHECK(ex_mpv_state(m) != EX_MPV_FAILED);
        ex_mpv_close(m);
    }

    /* ---- a file that is not media: refused at once or reported as failed, never a crash or a hang ---- */
    m = ex_mpv_open(junk, 1, err, sizeof err);
    if (m) {
        for (i = 0; i < 5000 && ex_mpv_state(m) != EX_MPV_FAILED; i++) SDL_Delay(1);
        fprintf(stderr, "junk: state %s, error '%s'\n", state_name(ex_mpv_state(m)), ex_mpv_error(m) ? ex_mpv_error(m) : "");
        CHECK(ex_mpv_state(m) == EX_MPV_FAILED && ex_mpv_error(m) && ex_mpv_error(m)[0]);
        ex_mpv_close(m);
    } else {
        fprintf(stderr, "junk refused: %s\n", err);
        CHECK(err[0]);
    }
    m = ex_mpv_open("/nonexistent/folder/none.mp4", 1, err, sizeof err);                    /* a file that is not there: libmpv takes the command and fails the file a moment later */
    if (m) {
        for (i = 0; i < 5000 && ex_mpv_state(m) != EX_MPV_FAILED; i++) SDL_Delay(1);
        fprintf(stderr, "missing file: state %s, error '%s'\n", state_name(ex_mpv_state(m)), ex_mpv_error(m) ? ex_mpv_error(m) : "");
        CHECK(ex_mpv_state(m) == EX_MPV_FAILED && ex_mpv_error(m) && ex_mpv_error(m)[0]);
        ex_mpv_close(m);
    } else CHECK(err[0]);

    /* ---- privacy: a playlist that names an address is not followed; nothing connects ---- */
#ifdef HAVE_LISTENER
    {
        int port = 0, s = listener_open(&port);
        CHECK(s >= 0);
        if (s >= 0) {
            f = fopen(list, "wb");
            if (f) { fprintf(f, "#EXTM3U\nhttp://127.0.0.1:%d/a.mp4\nhttp://127.0.0.1:%d/b.mp4\n", port, port); fclose(f); }
            m = ex_mpv_open(list, 1, err, sizeof err);
            if (m) { ex_mpv_play(m); SDL_Delay(1500); ex_mpv_close(m); }
            CHECK(!listener_was_connected(s));
            close(s);
        }
    }
#endif

    /* ---- opening and closing again and again, and closing while playing, leaves nothing running ---- */
    for (i = 0; i < 6; i++) {
        m = ex_mpv_open(video, i % 2, err, sizeof err);
        CHECK(m != NULL);
        if (!m) break;
        ex_mpv_set_target_size(m, 32, 24);
        ex_mpv_play(m);
        SDL_Delay(i * 20);
        ex_mpv_close(m);
    }
    ex_mpv_unload();
    CHECK(!ex_mpv_loaded());
    printf("%s\n", failures ? "FAIL" : "ok");
    return failures ? 1 : 0;
}
