/* pdf_real (R1): the document service against a REAL PDFium (the add-on package's), not the stand-in of pdf_loader and pdf_viewer. What those prove about the loader and
 * the thread, this proves about the library on a real document (tests/data/real.pdf, written by tools/make_test_pdf.py, its content is known): the 38 functions resolve, the
 * pages, their sizes after rotation, the title and the outline come out right, a page renders to the size asked for with the text drawn (not a blank page), the
 * text comes with a box for every character (accents too), a search finds the words on the right pages and respects the case switch, the links are reported
 * (an address, a jump inside the document, and nothing for a launch or a form submission), a damaged file is refused with a reason, and the privacy promise holds:
 * a document whose link, form submission, page action and script all name an address on the loopback makes nothing connect to it.
 * Usage: test_pdf_real <path of libpdfium> <tests/data/real.pdf> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_pdf.h"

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

static uint8_t *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    uint8_t *b;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *len = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(*len + 1);
    if (b && fread(b, 1, *len, f) != *len) { free(b); b = NULL; }
    fclose(f);
    return b;
}

static uint8_t *copy_of(const uint8_t *b, size_t len) { uint8_t *c = malloc(len + 1); if (c) memcpy(c, b, len); return c; }

/* waits for a result of the kind (up to 10 seconds: the first render loads fonts); the caller frees it */
static int wait_result(ExPdf *d, ExPdfKind kind, ExPdfResult *out) {
    int i;
    for (i = 0; i < 10000; i++) {
        ExPdfResult r;
        while (ex_pdf_poll(d, &r)) { if (r.kind == kind) { *out = r; return 1; } ex_pdf_result_free(&r); }
        SDL_Delay(1);
    }
    return 0;
}

static int has_text(const ExPdfResult *r, const char *ascii) {
    size_t n = strlen(ascii), i, k;
    for (i = 0; i + n <= r->nchars; i++) {
        for (k = 0; k < n; k++) if (r->chars[i + k] != (uint32_t)(unsigned char)ascii[k]) break;
        if (k == n) return 1;
    }
    return 0;
}

static size_t find_char(const ExPdfResult *r, uint32_t c) { size_t i; for (i = 0; i < r->nchars; i++) if (r->chars[i] == c) return i; return (size_t)-1; }

/* How many pixels of a rendered page are not the paper's white (the text is drawn if some are). */
static size_t dark_pixels(const ExPdfResult *r) {
    size_t i, n = 0;
    for (i = 0; i < (size_t)r->w * (size_t)r->h; i++) { const uint8_t *p = r->rgba + i * 4; if (p[0] < 128 && p[1] < 128 && p[2] < 128) n++; }
    return n;
}

static int search_pages(ExPdf *d, const char *q, int match_case, int pages[8], int *total) {
    ExPdfResult r;
    int np = 0, done = 0, i;
    *total = 0;
    if (!ex_pdf_request_search(d, q, match_case)) return -1;
    for (i = 0; i < 10 && !done; i++) {
        if (!wait_result(d, EX_PDF_SEARCH, &r)) return -1;
        { size_t k; for (k = 0; k < r.nhits; k++) { *total += 1; if (np < 8) pages[np++] = r.hits[k].page; } }
        done = r.done;
        ex_pdf_result_free(&r);
    }
    return done ? np : -1;
}

#ifdef HAVE_LISTENER
static int listener_open(int *port) {
    struct sockaddr_in a;
    socklen_t len = sizeof a;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return -1;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = 0;
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 8) != 0 || getsockname(s, (struct sockaddr *)&a, &len) != 0) { close(s); return -1; }
    *port = ntohs(a.sin_port);
    fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK);
    return s;
}
static int listener_was_connected(int s) { struct sockaddr_in a; socklen_t len = sizeof a; int c = accept(s, (struct sockaddr *)&a, &len); if (c >= 0) { close(c); return 1; } return 0; }
#endif

int main(int argc, char **argv) {
    char err[400] = "";
    size_t len = 0, i;
    uint8_t *bytes;
    ExPdf *d;
    const ExPdfInfo *info;
    ExPdfResult r;
    int pages[8], total, np;
    if (argc < 3) { fprintf(stderr, "usage: test_pdf_real <libpdfium> <real.pdf>\n"); return 2; }
    bytes = read_all(argv[2], &len);
    if (!bytes) { fprintf(stderr, "cannot read %s\n", argv[2]); return 2; }

    /* ---- the library ---- */
    CHECK(ex_pdf_load(argv[1], err, sizeof err) == 1);
    if (!ex_pdf_loaded()) { fprintf(stderr, "PDFium did not load: %s\n", err); return 1; }

    /* ---- the document: pages, sizes after the rotation, title and outline ---- */
    d = ex_pdf_open(copy_of(bytes, len), len, err, sizeof err);
    CHECK(d != NULL);
    if (!d) { fprintf(stderr, "open: %s\n", err); return 1; }
    info = ex_pdf_info(d);
    CHECK(info && info->pages == 3);
    if (info && info->pages == 3) {
        fprintf(stderr, "pages: %.1fx%.1f, %.1fx%.1f, %.1fx%.1f; title '%s'; %zu outline entries\n", info->w[0], info->h[0], info->w[1], info->h[1], info->w[2], info->h[2], info->title, info->ntoc);
        CHECK(info->w[0] > 594.5 && info->w[0] < 595.5 && info->h[0] > 841.5 && info->h[0] < 842.5);        /* A4 */
        CHECK(info->w[1] > 791.5 && info->w[1] < 792.5 && info->h[1] > 611.5 && info->h[1] < 612.5);        /* Letter turned on its side by /Rotate 90: the size after the rotation */
        CHECK(info->w[2] > 419.5 && info->w[2] < 420.5 && info->h[2] > 594.5 && info->h[2] < 595.5);        /* A5 */
        CHECK(strcmp(info->title, "Exhaust real test") == 0);
        CHECK(info->ntoc == 4);
        if (info->ntoc == 4) {
            CHECK(strcmp(info->toc[0].title, "Chapter one") == 0 && info->toc[0].depth == 0 && info->toc[0].page == 0);
            CHECK(strcmp(info->toc[1].title, "Section 1.1") == 0 && info->toc[1].depth == 1 && info->toc[1].page == 1);
            CHECK(strcmp(info->toc[2].title, "Chapter two") == 0 && info->toc[2].depth == 0 && info->toc[2].page == 2);
            CHECK(strcmp(info->toc[3].title, "Web") == 0 && info->toc[3].depth == 0 && info->toc[3].page == -1);   /* an address goes to no page */
        }
    }

    /* ---- rendering: the size asked for, opaque, and the text is there ---- */
    CHECK(ex_pdf_request_render(d, 0, 298, 421) != 0);
    CHECK(wait_result(d, EX_PDF_RENDER, &r));
    CHECK(r.w == 298 && r.h == 421 && r.page == 0 && r.rgba != NULL);
    if (r.rgba) {
        size_t dark = dark_pixels(&r);
        fprintf(stderr, "page 1 rendered: %zu dark pixels, alpha of the first %d\n", dark, r.rgba[3]);
        CHECK(dark > 200 && dark < (size_t)r.w * (size_t)r.h / 4);                     /* text on white paper, not a blank page and not a black one */
        CHECK(r.rgba[3] == 255 && r.rgba[(size_t)(r.w * r.h - 1) * 4 + 3] == 255);
        CHECK(r.rgba[0] > 200 && r.rgba[1] > 200 && r.rgba[2] > 200);                  /* the corner is paper */
    }
    ex_pdf_result_free(&r);
    CHECK(ex_pdf_request_render(d, 1, 396, 306) != 0 && wait_result(d, EX_PDF_RENDER, &r) && r.w == 396 && r.h == 306 && dark_pixels(&r) > 100);   /* the rotated page */
    ex_pdf_result_free(&r);
    CHECK(ex_pdf_request_render(d, 0, 1200, 1697) != 0 && wait_result(d, EX_PDF_RENDER, &r) && r.w == 1200 && r.h == 1697);                          /* a big one */
    ex_pdf_result_free(&r);

    /* ---- the text with a box for every character ---- */
    CHECK(ex_pdf_request_text(d, 0) != 0 && wait_result(d, EX_PDF_TEXT, &r));
    CHECK(r.nchars > 30 && has_text(&r, "Exhaust test document") && has_text(&r, "The needle is on page one."));
    if (r.nchars > 30) {
        size_t k = find_char(&r, (uint32_t)'E');
        CHECK(k != (size_t)-1);
        if (k != (size_t)-1) {                                                          /* the heading starts at x = 72, 24 points high, near the top: PDF space, origin at the bottom left */
            float l = r.boxes[k * 4], b = r.boxes[k * 4 + 1], rr = r.boxes[k * 4 + 2], t = r.boxes[k * 4 + 3];
            fprintf(stderr, "box of the first E: l %.1f b %.1f r %.1f t %.1f\n", l, b, rr, t);
            CHECK(l > 70 && l < 76 && rr > l && t > b && b > 750 && t < 800);
        }
    }
    ex_pdf_result_free(&r);
    CHECK(ex_pdf_request_text(d, 2) != 0 && wait_result(d, EX_PDF_TEXT, &r));
    CHECK(has_text(&r, "needle") && find_char(&r, 0xE9) != (size_t)-1 && find_char(&r, 0xFC) != (size_t)-1 && find_char(&r, 0xEF) != (size_t)-1);   /* accents come out as Unicode */
    ex_pdf_result_free(&r);

    /* ---- search: the pages that have the word, and the case switch ---- */
    np = search_pages(d, "needle", 0, pages, &total);
    CHECK(np == 2 && total == 2 && pages[0] == 0 && pages[1] == 2);
    np = search_pages(d, "NEEDLE", 0, pages, &total);
    CHECK(np == 2 && total == 2);                                                       /* without regard to case */
    np = search_pages(d, "NEEDLE", 1, pages, &total);
    CHECK(np == 0 && total == 0);                                                       /* with it: none */
    np = search_pages(d, "page one", 1, pages, &total);
    CHECK(total >= 2 && pages[0] == 0);                                                 /* "page one" on page 1, and "Back to page one" on page 3 */
    np = search_pages(d, "no such words anywhere", 0, pages, &total);
    CHECK(np == 0 && total == 0);

    /* ---- links: an address, a jump inside the document, nothing for a launch or a form ---- */
    CHECK(ex_pdf_request_links(d, 0) != 0 && wait_result(d, EX_PDF_LINKS, &r));
    {
        int saw_uri = 0, saw_jump = 0;
        fprintf(stderr, "page 1 has %zu links\n", r.nlinks);
        for (i = 0; i < r.nlinks; i++) {
            fprintf(stderr, "  link %zu: box %.0f %.0f %.0f %.0f page %d uri '%s'\n", i, r.links[i].l, r.links[i].b, r.links[i].r, r.links[i].t, r.links[i].page, r.links[i].uri);
            if (!strcmp(r.links[i].uri, "https://example.org/x") && r.links[i].page == -1) saw_uri = 1;
            if (r.links[i].page == 2 && !r.links[i].uri[0]) saw_jump = 1;
        }
        CHECK(saw_uri && saw_jump);
        CHECK(r.nlinks >= 2 && r.nlinks <= 4);
    }
    ex_pdf_result_free(&r);
    CHECK(ex_pdf_request_links(d, 1) != 0 && wait_result(d, EX_PDF_LINKS, &r));
    for (i = 0; i < r.nlinks; i++) CHECK(!r.links[i].uri[0] && r.links[i].page == -1);   /* a Launch action is not an address and not a page: it is reported as nothing */
    ex_pdf_result_free(&r);
    CHECK(ex_pdf_request_links(d, 2) != 0 && wait_result(d, EX_PDF_LINKS, &r));
    { int back = 0; for (i = 0; i < r.nlinks; i++) if (r.links[i].page == 0) back = 1; CHECK(back); }   /* a GoTo action */
    ex_pdf_result_free(&r);

    /* ---- a page out of range and a request after close are harmless ---- */
    ex_pdf_request_render(d, 9, 100, 100);
    ex_pdf_request_text(d, -1);
    SDL_Delay(100);
    while (ex_pdf_poll(d, &r)) ex_pdf_result_free(&r);
    ex_pdf_close(d);

    /* ---- damaged files: refused with a reason, never a crash ---- */
    CHECK(ex_pdf_open(copy_of((const uint8_t *)"%PDF-1.7\nnot a document at all", 30), 30, err, sizeof err) == NULL && err[0]);
    CHECK(ex_pdf_open(copy_of((const uint8_t *)"", 0), 0, err, sizeof err) == NULL && err[0]);
    {   /* cut in the middle: PDFium may repair it or refuse it; either way no crash, and an opened one can be closed */
        ExPdf *t = ex_pdf_open(copy_of(bytes, len / 2), len / 2, err, sizeof err);
        fprintf(stderr, "half a file: %s\n", t ? "opened" : err);
        if (t) ex_pdf_close(t);
    }

    /* ---- privacy: addresses on the loopback in a link, a form submission, the page's own action and the script: nothing connects ---- */
#ifdef HAVE_LISTENER
    {
        int port = 0, s = listener_open(&port), pass;
        CHECK(s >= 0);
        if (s >= 0) {
            uint8_t *priv = copy_of(bytes, len);
            size_t off = 0, hits = 0;
            char digits[8];
            snprintf(digits, sizeof digits, "%05d", port);
            for (off = 0; priv && off + 15 <= len; off++) if (!memcmp(priv + off, "127.0.0.1:00000", 15)) { memcpy(priv + off + 10, digits, 5); hits++; }
            CHECK(hits == 4);
            for (pass = 0; pass < 3 && priv; pass++) {
                ExPdf *p = ex_pdf_open(copy_of(priv, len), len, err, sizeof err);
                CHECK(p != NULL);
                if (!p) break;
                for (i = 0; i < 3; i++) {
                    ex_pdf_request_render(p, (int)i, 200, 260);
                    if (wait_result(p, EX_PDF_RENDER, &r)) ex_pdf_result_free(&r);
                    ex_pdf_request_text(p, (int)i);
                    if (wait_result(p, EX_PDF_TEXT, &r)) ex_pdf_result_free(&r);
                    ex_pdf_request_links(p, (int)i);
                    if (wait_result(p, EX_PDF_LINKS, &r)) {
                        size_t k;
                        for (k = 0; k < r.nlinks; k++) if (r.links[k].uri[0]) fprintf(stderr, "  (reported, not opened: %s)\n", r.links[k].uri);
                        ex_pdf_result_free(&r);
                    }
                }
                np = search_pages(p, "needle", 0, pages, &total);
                (void)np;
                SDL_Delay(200);
                ex_pdf_close(p);
            }
            CHECK(!listener_was_connected(s));
            close(s);
            free(priv);
        }
    }
#endif

    free(bytes);
    ex_pdf_unload();
    CHECK(!ex_pdf_loaded());
    printf("%s\n", failures ? "FAIL" : "ok");
    return failures ? 1 : 0;
}
