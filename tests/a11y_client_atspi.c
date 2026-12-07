#define _GNU_SOURCE
/* A screen reader's side of the Linux accessibility interface (AT-SPI), for the CI job that runs Exhaust with the real adapter (sub-slice 7h): it finds
 * the application on the accessibility bus, its window and its root, the widget that has the keyboard focus (by name), presses the Settings button
 * through the action interface, and sees the settings page appear. Exits 0 when all of that worked, else 1 with what was missing on stderr.
 * Build: cc a11y_client_atspi.c $(pkg-config --cflags --libs atspi-2) */
#include <atspi/atspi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define MAXDEPTH 40

static int contains_ci(const char *s, const char *what) { return s && strcasestr(s, what) != NULL; }

/* The first descendant (depth first) with this name and role; role -1: any. */
static AtspiAccessible *find_named(AtspiAccessible *a, const char *name, int role, int depth) {
    gint n, i;
    gchar *nm;
    if (!a || depth > MAXDEPTH) return NULL;
    nm = atspi_accessible_get_name(a, NULL);
    if (nm && !strcmp(nm, name) && (role < 0 || (int)atspi_accessible_get_role(a, NULL) == role)) { g_free(nm); return g_object_ref(a); }
    g_free(nm);
    n = atspi_accessible_get_child_count(a, NULL);
    for (i = 0; i < n; i++) {
        AtspiAccessible *c = atspi_accessible_get_child_at_index(a, i, NULL), *f;
        if (!c) continue;
        f = find_named(c, name, role, depth + 1);
        g_object_unref(c);
        if (f) return f;
    }
    return NULL;
}

/* A descendant that has the keyboard focus. */
static AtspiAccessible *find_focused(AtspiAccessible *a, int depth) {
    AtspiStateSet *st;
    gint n, i;
    if (!a || depth > MAXDEPTH) return NULL;
    st = atspi_accessible_get_state_set(a);
    if (st) {
        gboolean f = atspi_state_set_contains(st, ATSPI_STATE_FOCUSED);
        g_object_unref(st);
        if (f) return g_object_ref(a);
    }
    n = atspi_accessible_get_child_count(a, NULL);
    for (i = 0; i < n; i++) {
        AtspiAccessible *c = atspi_accessible_get_child_at_index(a, i, NULL), *f;
        if (!c) continue;
        f = find_focused(c, depth + 1);
        g_object_unref(c);
        if (f) return f;
    }
    return NULL;
}

/* What is on the bus, for the log when something is missing. */
static void dump(AtspiAccessible *a, int depth) {
    gint n, i;
    gchar *nm = atspi_accessible_get_name(a, NULL), *rn = atspi_accessible_get_role_name(a, NULL);
    printf("%*s[%s] \"%s\"\n", depth * 2, "", rn ? rn : "?", nm ? nm : "");
    g_free(nm); g_free(rn);
    if (depth >= 4) return;
    n = atspi_accessible_get_child_count(a, NULL);
    for (i = 0; i < n && i < 12; i++) {
        AtspiAccessible *c = atspi_accessible_get_child_at_index(a, i, NULL);
        if (c) { dump(c, depth + 1); g_object_unref(c); }
    }
}

/* What the client can see under a window when it gives up looking for a button (ISSUES 75: "no button named Settings" repeated in CI with the window and the focused widget
 * found; whether the tree had not arrived or the name differed could not be told): how many nodes, and every push button's name, to stderr. */
static void survey(AtspiAccessible *a, int depth, int *nodes, int *buttons) {
    gint n, i;
    if (depth > 12 || *nodes > 5000) return;
    (*nodes)++;
    if (atspi_accessible_get_role(a, NULL) == ATSPI_ROLE_PUSH_BUTTON && *buttons < 60) {
        gchar *nm = atspi_accessible_get_name(a, NULL);
        fprintf(stderr, "  button \"%s\"\n", nm ? nm : "");
        g_free(nm);
        (*buttons)++;
    }
    n = atspi_accessible_get_child_count(a, NULL);
    for (i = 0; i < n; i++) {
        AtspiAccessible *c = atspi_accessible_get_child_at_index(a, i, NULL);
        if (c) { survey(c, depth + 1, nodes, buttons); g_object_unref(c); }
    }
}

/* libatspi keeps each node's children in a cache that the events of the application update, and events are handled only by a GLib main loop, which
 * this client does not run: a walk made before the whole tree arrived stayed as it was for every retry (ISSUES 75: "no button named Settings" with 16
 * nodes seen, while a second client started at that moment saw all of them). The application's cache is turned off where it is found; before each retry
 * the client also handles what is waiting and drops what was kept. */
static void refresh(AtspiAccessible *a) {
    int k;
    for (k = 0; k < 1000 && g_main_context_iteration(NULL, FALSE); k++) {}
    if (a) atspi_accessible_clear_cache(a);
}

/* The application's window as it is now: the program may put a new root above the node that was its window a moment ago (ISSUES 75), so a client
 * that keeps the first one it saw walks only a part of the tree. */
static AtspiAccessible *find_window(AtspiAccessible *app) {
    AtspiAccessible *win = NULL;
    gint n = atspi_accessible_get_child_count(app, NULL), i;
    for (i = 0; i < n && !win; i++) {
        AtspiAccessible *c = atspi_accessible_get_child_at_index(app, i, NULL);
        if (c && (atspi_accessible_get_role(c, NULL) == ATSPI_ROLE_FRAME || atspi_accessible_get_role(c, NULL) == ATSPI_ROLE_WINDOW)) win = c; else if (c) g_object_unref(c);   /* AccessKit gives a window the role frame */
    }
    return win;
}

/* Before a retry: handle what is waiting, drop what was kept, and take the window again. */
static AtspiAccessible *again(AtspiAccessible *app, AtspiAccessible *win) {
    AtspiAccessible *w;
    refresh(app);
    w = find_window(app);
    if (!w) return win;
    if (win) g_object_unref(win);
    return w;
}

static AtspiAccessible *find_app(void) {
    AtspiAccessible *desktop = atspi_get_desktop(0);
    gint n = atspi_accessible_get_child_count(desktop, NULL), i;
    for (i = 0; i < n; i++) {
        AtspiAccessible *app = atspi_accessible_get_child_at_index(desktop, i, NULL);
        gchar *nm = app ? atspi_accessible_get_name(app, NULL) : NULL;
        int is = contains_ci(nm, "exhaust");
        g_free(nm);
        if (is) return app;
        if (app) g_object_unref(app);
    }
    return NULL;
}

int main(int argc, char **argv) {
    AtspiAccessible *app = NULL, *win = NULL, *focused, *button, *page;
    int tries, failed = 0;
    gchar *nm;
    const char *press = argc > 1 ? argv[1] : "Settings", *after = argc > 2 ? argv[2] : "Appearance";
    if (atspi_init() > 1) { fprintf(stderr, "no accessibility bus\n"); return 1; }
    for (tries = 0; tries < 60 && !app; tries++) { app = find_app(); if (!app) sleep(1); }
    if (!app) { fprintf(stderr, "the application never appeared on the accessibility bus\n"); return 1; }
    printf("found the application\n");
    atspi_accessible_set_cache_mask(app, ATSPI_CACHE_NONE);         /* ask the application every time: a cached list of children went stale (ISSUES 75) */
    atspi_accessible_clear_cache(app);
    /* the window and its root */
    for (tries = 0; tries < 20 && !(win = find_window(app)); tries++) sleep(1);
    if (!win) {
        AtspiAccessible *desktop = atspi_get_desktop(0);
        fprintf(stderr, "the application has no window; what the bus shows:\n");
        dump(desktop, 0);
        fflush(stdout);
        return 1;
    }
    nm = atspi_accessible_get_name(win, NULL);
    printf("found the window \"%s\"\n", nm ? nm : "");
    g_free(nm);
    /* The tree reaches the bus a moment after the window does (the program sends it when the screen reader attaches): wait for the button, then for the focus. */
    for (tries = 0, button = NULL; tries < 20 && !button; tries++) { win = again(app, win); button = find_named(win, press, ATSPI_ROLE_PUSH_BUTTON, 0); if (!button) sleep(1); }
    /* the widget that has the focus, by name */
    for (tries = 0, focused = NULL; tries < 10 && !focused; tries++) { win = again(app, win); focused = find_focused(win, 0); if (!focused) sleep(1); }
    if (!focused) { fprintf(stderr, "no widget has the keyboard focus\n"); failed = 1; }
    else {
        nm = atspi_accessible_get_name(focused, NULL);
        printf("the focused widget is \"%s\"\n", nm ? nm : "");
        if (!nm || !*nm) { fprintf(stderr, "the focused widget has no name\n"); failed = 1; }
        g_free(nm);
        g_object_unref(focused);
    }
    /* a press reaches a button */
    if (!button) {
        int nodes = 0, buttons = 0;
        fprintf(stderr, "no button named \"%s\"; what the client sees under the window:\n", press);
        survey(win, 0, &nodes, &buttons);
        fprintf(stderr, "  (%d nodes, %d push buttons listed)\n", nodes, buttons);
        failed = 1;
    }
    else {
        AtspiAction *act = atspi_accessible_get_action_iface(button);
        if (!act || atspi_action_get_n_actions(act, NULL) < 1) { fprintf(stderr, "the button has no action\n"); failed = 1; }
        else if (!atspi_action_do_action(act, 0, NULL)) { fprintf(stderr, "the action failed\n"); failed = 1; }
        else printf("pressed \"%s\"\n", press);
        if (act) g_object_unref(act);
        g_object_unref(button);
        for (tries = 0, page = NULL; tries < 20 && !page; tries++) { win = again(app, win); page = find_named(win, after, -1, 0); if (!page) sleep(1); }
        if (!page) { fprintf(stderr, "after the press there is no \"%s\"\n", after); failed = 1; }
        else { printf("the press worked: \"%s\" is there\n", after); g_object_unref(page); }
    }
    g_object_unref(win); g_object_unref(app);
    return failed;
}
