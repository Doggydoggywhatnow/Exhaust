/* panels (sub-slice 4c): the panels and dialogs work on a real vault, headless: the quick switcher, the command palette, search,
 * backlinks (with unlinked mentions and the Link action), outgoing links, tags, properties, outline (with reordering), footnotes,
 * bookmarks, link suggestions, and renaming a note with the link update. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "exhaust_history.h"
#include "exhaust_notes.h"
#include "exhaust_panels.h"
#include "exhaust_platform.h"
#include "exhaust_query.h"
#include "exhaust_spell.h"
#include "exhaust_a11y.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

#define V "panels_test_vault"

typedef struct Fake {
    ExPanels *p;
    ExVault *vault;
    char opened[260]; size_t offset; int opens;
    char active[260];
    char *active_heap;                                    /* what active_path hands out: freed when the open note is closed or changes, like the application's own (ISSUES 126) */
    char msg[300];
    int moved; char moved_from[260], moved_to[260];
    char *replaced; size_t selected_from;
    int fileop; char fop_path[260], fop_arg[260]; int fop_count;
} Fake;
static Fake F;
static ExUi *g_ui;

static void put(const char *rel, const char *text) {
    char p[400], *d, *s;
    snprintf(p, sizeof p, V "/%s", rel);
    d = malloc(strlen(p) + 1); strcpy(d, p);
    s = strrchr(d, '/'); if (s) { *s = 0; ex_platform_make_dirs(d); }
    free(d);
    ex_platform_write_file_atomic(p, text, strlen(text));
}

static void h_open(void *u, const char *path, size_t offset, int nt) { (void)u; (void)nt; snprintf(F.opened, sizeof F.opened, "%s", path); F.offset = offset; F.opens++; }
static void drop_active_heap(void) { if (F.active_heap) { memset(F.active_heap, '#', strlen(F.active_heap)); free(F.active_heap); F.active_heap = NULL; } }
/* The path of the open note lives in the note and dies with it (`ex_notes_close` frees it): the string is a heap copy that is freed when the note closes or another one opens. A
   frame that keeps the pointer across a call into the host reads freed memory, which ASan reports (the real program did in a rename of the open note). */
static const char *h_active(void *u) {
    (void)u;
    if (F.active_heap && strcmp(F.active_heap, F.active)) drop_active_heap();
    if (!F.active[0]) return NULL;
    if (!F.active_heap) { F.active_heap = malloc(strlen(F.active) + 1); strcpy(F.active_heap, F.active); }
    return F.active_heap;
}
static char *h_text(void *u, size_t *len) { char p[400]; (void)u; snprintf(p, sizeof p, V "/%s", F.active); return F.active[0] ? ex_platform_read_file(p, len) : NULL; }
static char *h_read(void *u, const char *path, size_t *len) { char p[400]; (void)u; snprintf(p, sizeof p, V "/%s", path); return ex_platform_read_file(p, len); }
static int h_replace(void *u, const char *path, const char *text, size_t len) { char p[400]; (void)u; free(F.replaced); F.replaced = malloc(len + 1); memcpy(F.replaced, text, len); F.replaced[len] = 0; snprintf(p, sizeof p, V "/%s", path); return ex_platform_write_file_atomic(p, text, len); }
static void h_select(void *u, size_t from, size_t to) { (void)u; (void)to; F.selected_from = from; }
static void h_msg(void *u, const char *t) { (void)u; snprintf(F.msg, sizeof F.msg, "%s", t); }
static int h_move(void *u, const char *from, const char *to) {
    char a[500], b[500], *d, *s;
    (void)u;
    snprintf(a, sizeof a, V "/%s", from); snprintf(b, sizeof b, V "/%s", to);
    d = malloc(strlen(b) + 1); strcpy(d, b); s = strrchr(d, '/'); if (s) { *s = 0; ex_platform_make_dirs(d); } free(d);
    if (!strcmp(from, F.active)) { drop_active_heap(); snprintf(F.active, sizeof F.active, "%s", to); }   /* the application closes the moved note and opens it under its new name */
    F.moved++; snprintf(F.moved_from, sizeof F.moved_from, "%s", from); snprintf(F.moved_to, sizeof F.moved_to, "%s", to);
    return ex_platform_rename_noreplace(a, b);
}
static void h_flush(void *u) { (void)u; }
static int h_fileop(void *u, int op, const char *path, const char *arg) {
    (void)u;
    F.fileop = op; F.fop_count++;
    snprintf(F.fop_path, sizeof F.fop_path, "%s", path); snprintf(F.fop_arg, sizeof F.fop_arg, "%s", arg ? arg : "");
    if (op == EX_FILEOP_DELETE) return ex_vault_delete(F.vault, path) == EX_VAULT_OK ? 0 : -1;
    if (op == EX_FILEOP_NEW_FOLDER) return ex_vault_create_folder(F.vault, path, arg, NULL) == EX_VAULT_OK ? 0 : -1;
    return 0;
}
static float row_y(ExWidget *tree, const char *rel) {
    float y;
    for (y = tree->y + 1; y < tree->y + tree->h; y += 3) { const ExNode *n = ex_tree_node_at(g_ui, tree, y, 0); if (n && !strcmp(n->rel, rel)) return y; }
    return -1;
}
static char g_clicked[200]; static int g_nclicks;
static void on_link_click(void *u, const char *t, const char *h, const char *b) { (void)u; (void)h; (void)b; snprintf(g_clicked, sizeof g_clicked, "%s", t); g_nclicks++; }
static int dummy_mouse(ExWidget *w, ExMouse k, float x, float y, ExWidget *u, void *user) { (void)w; (void)k; (void)x; (void)y; (void)u; (void)user; return 0; }
static char g_expanded[4000];
static char g_hist_rel[260], g_hist_label[300], *g_hist_old, g_hist_diff[6000]; static size_t g_hist_len; static int g_hist_calls;
static void h_history(void *u, const char *rel, const char *label, const char *old_text, size_t len, const char *diff) {
    (void)u;
    snprintf(g_hist_rel, sizeof g_hist_rel, "%s", rel); snprintf(g_hist_label, sizeof g_hist_label, "%s", label);
    free(g_hist_old); g_hist_old = malloc(len + 1); memcpy(g_hist_old, old_text, len); g_hist_old[len] = 0; g_hist_len = len;
    snprintf(g_hist_diff, sizeof g_hist_diff, "%s", diff); g_hist_calls++;
}
static char g_ask_text[100]; static int g_ask_text_n, g_ask_confirm, g_ask_choice = -1;
static void ask_text_cb(const char *text, void *arg) { (void)arg; snprintf(g_ask_text, sizeof g_ask_text, "%s", text); g_ask_text_n++; }
static void ask_confirm_cb(int button, void *arg) { (void)arg; g_ask_confirm = button; }
static void ask_choice_cb(size_t index, void *arg) { (void)arg; g_ask_choice = (int)index; }
static void h_query(void *u, const char *path, const char *text) { (void)u; (void)path; snprintf(g_expanded, sizeof g_expanded, "%s", text); }

static ExWidget *label_text(ExWidget *w, const char *text) {          /* a label by the text it shows */
    for (; w; w = w->next) {
        ExWidget *r;
        if (w->type == EX_WIDGET_LABEL && w->text && !strcmp(w->text, text)) return w;
        if ((r = label_text(w->first_child, text)) != NULL) return r;
    }
    return NULL;
}
static ExWidget *find(ExWidget *w, ExWidgetType type, const char *name) {
    for (; w; w = w->next) {
        ExWidget *r;
        if (w->type == type && w->name && !strcmp(w->name, name)) return w;
        if ((r = find(w->first_child, type, name)) != NULL) return r;
    }
    return NULL;
}

static void pump(int ms) {
    int i;
    for (i = 0; i < ms / 5; i++) { ex_panels_update(F.p); SDL_Delay(5); }
}
static int wait_rows(ExWidget *list, size_t min, int ms) {
    int i;
    for (i = 0; i < ms / 5; i++) { ex_panels_update(F.p); if (ex_list_count(list) >= min) return 1; SDL_Delay(5); }
    return ex_list_count(list) >= min;
}
static int has_row(ExWidget *list, const char *text) {
    size_t i;
    for (i = 0; i < ex_list_count(list); i++) if (strstr(ex_list_row(list, i)->text, text)) return 1;
    return 0;
}

/* ---- the context menu of text (W3) ---- */
static struct { char suggest_for[64]; char added[64]; int adds, ignores; char copied[300]; char opened[300], heading[100]; int opens, edits; ExSpell *spell; char clip[300]; int long_sug; } M;
#define LONG_SUG "thequickbrownfoxjumpsoverthelazydogagainandagainuntilitstops"
static size_t m_suggest(void *u, const char *w, size_t n, char out[][64], size_t max) {
    (void)u; snprintf(M.suggest_for, sizeof M.suggest_for, "%.*s", (int)n, w);
    if (M.long_sug && max) { snprintf(out[0], 64, "%s", LONG_SUG); return 1; }   /* a suggestion longer than the menu */
    return ex_spell_suggest(M.spell, w, n, out, max);
}
static void m_spell(void *u, const char *w, size_t n, int remember) { (void)u; snprintf(M.added, sizeof M.added, "%.*s", (int)n, w); if (remember) M.adds++; else M.ignores++; }
static void m_open(void *u, const char *t, const char *h, const char *b) { (void)u; (void)b; snprintf(M.opened, sizeof M.opened, "%s", t); snprintf(M.heading, sizeof M.heading, "%s", h); M.opens++; }
static void m_copy(void *u, const char *t) { (void)u; snprintf(M.copied, sizeof M.copied, "%s", t); }
static void m_edit(void *u) { (void)u; M.edits++; }
static char *m_clip_get(void *u) { (void)u; char *c = malloc(strlen(M.clip) + 1); if (c) strcpy(c, M.clip); return c; }
static void m_clip_set(void *u, const char *t) { (void)u; snprintf(M.clip, sizeof M.clip, "%s", t); }
static int m_clip_has(void *u) { (void)u; return M.clip[0] != 0; }

static char *doc_text(ExDoc *d) { size_t n = ex_buffer_size(ex_doc_buffer(d)); char *t = malloc(n + 1); if (t) { ex_buffer_read(ex_doc_buffer(d), 0, t, n); t[n] = 0; } return t; }
/* The window position of a text offset. */
static void at_offset(ExWidget *ed, ExRenderer *r, size_t off, float *x, float *y) {
    float cx, cy, cw, ch;
    ex_doc_set_caret(ex_editor_doc(ed->editor), off);
    ex_editor_caret_rect(ed->editor, r, &cx, &cy, &cw, &ch);
    *x = cx + 2.0f; *y = cy + ch / 2.0f;
}
static void menu_frame(ExWidget *root) { ex_ui_layout(g_ui, root, 700, 360); ex_ui_draw(g_ui, root, 0); }
static void type(const char *s) { ex_ui_text_input(g_ui, s, strlen(s)); }
static void key(ExKey k, int mods) { ex_ui_key(g_ui, k, mods); }
static int menu_has(ExWidget *overlay, const char *label) { return overlay && find(overlay, EX_WIDGET_BUTTON, label) != NULL; }
static void pick(ExWidget *overlay, const char *title, const char *label) {
    ExWidget *b = overlay ? find(overlay, EX_WIDGET_BUTTON, label) : NULL;
    (void)title;
    if (b && b->on_click) { b->on_click(b, b->on_click_user); return; }
    fprintf(stderr, "no entry \"%s\" in the menu\n", label);
    failures++;
}


static void shot(ExRenderer *r, ExWidget *root, const char *path) {
    int w, h, i;
    uint8_t *px;
    FILE *f;
    ex_renderer_size(r, &w, &h);
    ex_ui_layout(g_ui, root, (float)w, (float)h);
    ex_renderer_clear(r, ex_theme_color(ex_ui_theme(g_ui), EX_COLOR_BACKGROUND));
    ex_ui_draw(g_ui, root, 1);
    if (ex_panels_overlay(F.p)) { ExWidget *ov = ex_panels_overlay(F.p); ex_ui_layout(g_ui, ov, (float)w, (float)h); ex_ui_draw(g_ui, ov, 1); }
    px = ex_renderer_read_rgb(r, &w, &h);
    f = px ? fopen(path, "wb") : NULL;
    if (f) { fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(px, 1, (size_t)w * (size_t)h * 3, f); fclose(f); }
    (void)i;
    free(px);
}

int main(void) {
    ExTheme theme;
    ExRenderer *r;
    ExWidget *tree, *files, *list, *root;
    ExSettings *settings;
    ExFeatures *features;
    ExCommands *commands;
    ExWorkspace *ws;
    ExPanelsInit pi;
    char index_path[300];
    char *t;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    ex_platform_remove_tree(V);
    ex_platform_remove_tree("panels_test_index");
    put("Daily notes.md", "# Daily notes\n\nToday.\n");
    put("Alpha.md", "---\ntags: [work]\nstatus: active\naliases: [First]\n---\n# Alpha\n\nSee [[Beta]] and [[Missing note]]. #project/x\n\n## Details\n\nText with a note[^a] ^blk1\n\n# Second\n\nMore.\n\n[^a]: The footnote.\n");
    put("Beta.md", "# Beta\n\nBeta links to [[Alpha]]. Mentions Alpha without a link, and alpha again.\n\n#work\n");
    put("Gamma.md", "---\nstatus: waiting\n---\nPlain note about Beta, not linked.\n");
    ex_theme_init_builtin(&theme, EX_THEME_DARK);
    r = ex_renderer_create("panels", 1000, 700);
    g_ui = ex_ui_create(r, &theme, 16.0f);
    F.vault = ex_vault_open(V);
    settings = ex_settings_open(V "/.exhaust", NULL);
    features = ex_features_create(settings);
    commands = ex_commands_create(features);
    ws = ex_ws_create();
    files = ex_explorer_sidebar(g_ui, F.vault, NULL, NULL, &tree);
    memset(&pi, 0, sizeof pi);
    snprintf(index_path, sizeof index_path, "panels_test_index/index.db");
    pi.ui = g_ui; pi.vault_root = ex_vault_path(F.vault); pi.vault_id = ex_vault_id(F.vault); pi.settings = settings; pi.features = features; pi.commands = commands; pi.ws = ws; pi.files = files;
    pi.index_path = index_path;
    pi.host.open_note = h_open; pi.host.active_path = h_active; pi.host.active_text = h_text; pi.host.read_text = h_read; pi.host.replace_text = h_replace;
    pi.host.select_range = h_select; pi.host.move_file = h_move; pi.host.message = h_msg; pi.host.flush_notes = h_flush; pi.host.query_results = h_query; pi.host.file_op = h_fileop; pi.host.history_version = h_history;
    F.p = ex_panels_create(&pi);
    CHECK(F.p != NULL);
    if (!F.p) return 1;
    ex_panels_register(F.p);
    root = ex_widget_box(g_ui, 0, "root");
    root->width = ex_size_grow(); root->height = ex_size_grow();
    ex_panels_left(F.p)->width = ex_size_px(g_ui, 300);
    ex_panels_right(F.p)->width = ex_size_px(g_ui, 340);
    ex_panels_left(F.p)->bg_token = ex_panels_right(F.p)->bg_token = EX_COLOR_BACKGROUND_ALT;
    ex_widget_add(root, ex_panels_left(F.p));
    { ExWidget *mid = ex_widget_label(g_ui, "(the open note)"); mid->width = ex_size_grow(); mid->height = ex_size_grow(); mid->pad_x = 2; mid->pad_y = 2; mid->text_token = EX_COLOR_TEXT_MUTED; ex_widget_add(root, mid); }
    ex_widget_add(root, ex_panels_right(F.p));
    {   int i; for (i = 0; i < 400 && !ex_panels_index_ready(F.p); i++) { ex_panels_update(F.p); SDL_Delay(10); } }
    CHECK(ex_panels_index_ready(F.p));

    /* search: results, the file row and its matches; a click opens the note at the match */
    ex_panels_search_for(F.p, "beta");
    list = find(root, EX_WIDGET_LIST, "Search results");
    CHECK(list && wait_rows(list, 3, 3000));
    CHECK(list && has_row(list, "Alpha") && has_row(list, "Beta") && has_row(list, "Gamma"));
    if (list) {
        size_t i;
        for (i = 0; i < ex_list_count(list); i++) if (ex_list_row(list, i)->indent == 1 && strstr(ex_list_row(list, i)->text, "Beta links")) break;
        CHECK(i < ex_list_count(list));
        if (i < ex_list_count(list)) { ex_list_select(list, i); ex_ui_set_focus(g_ui, list); key(EX_KEY_ENTER, 0); CHECK(!strcmp(F.opened, "Beta.md") && F.offset > 0); }
    }
    ex_panels_search_for(F.p, "tag:#work");
    pump(600);
    CHECK(list && wait_rows(list, 2, 3000) && has_row(list, "Alpha") && has_row(list, "Beta") && !has_row(list, "Gamma"));
    CHECK(!strcmp(ex_ws_search_text(ws), "tag:#work"));
    ex_panels_search_for(F.p, "(unclosed");
    pump(600);
    CHECK(ex_list_count(list) == 0);

    /* backlinks of Alpha: linked and unlinked mentions, and the Link action */
    snprintf(F.active, sizeof F.active, "Alpha.md");
    ex_panels_show(F.p, "backlinks");
    list = find(root, EX_WIDGET_LIST, "Linked mentions");
    CHECK(list && wait_rows(list, 2, 3000));
    CHECK(list && has_row(list, "Beta") && has_row(list, "Beta links to"));
    {
        ExWidget *unl = find(root, EX_WIDGET_LIST, "Unlinked mentions"), *b = find(root, EX_WIDGET_BUTTON, "Show unlinked mentions");
        CHECK(unl && b);
        if (b && b->on_click) b->on_click(b, b->on_click_user);
        CHECK(unl && wait_rows(unl, 2, 3000));
        CHECK(unl && has_row(unl, "Mentions Alpha") && ex_list_row(unl, 1)->action != NULL);
        if (unl && ex_list_count(unl) >= 2) {
            ex_list_select(unl, 1);
            { ExListHandlers *dummy = NULL; (void)dummy; }
        }
    }

    /* outgoing links: resolved and unresolved */
    ex_panels_show(F.p, "outgoing");
    list = find(root, EX_WIDGET_LIST, "Outgoing links");
    CHECK(list && wait_rows(list, 2, 3000) && has_row(list, "Beta") && has_row(list, "Missing note"));
    if (list) {
        size_t i;
        for (i = 0; i < ex_list_count(list); i++) if (strstr(ex_list_row(list, i)->text, "Missing")) { CHECK(ex_list_row(list, i)->muted); ex_list_select(list, i); ex_ui_set_focus(g_ui, list); key(EX_KEY_ENTER, 0); CHECK(!strcmp(F.opened, "Missing note.md")); }
    }

    /* tags (nested), properties */
    ex_panels_show(F.p, "tags");
    list = find(root, EX_WIDGET_LIST, "Tags");
    CHECK(list && wait_rows(list, 3, 3000) && has_row(list, "#work") && has_row(list, "#project") && has_row(list, "#x"));
    ex_panels_show(F.p, "properties");
    list = find(root, EX_WIDGET_LIST, "Properties");
    CHECK(list && wait_rows(list, 3, 3000) && has_row(list, "status") && has_row(list, "tags") && has_row(list, "aliases"));

    /* outline and footnotes of the active note; reordering a section */
    ex_panels_show(F.p, "outline");
    list = find(root, EX_WIDGET_LIST, "Outline");
    CHECK(list && wait_rows(list, 3, 3000) && has_row(list, "Alpha") && has_row(list, "Details") && has_row(list, "Second"));
    if (list && ex_list_count(list) == 3) {
        ExListHandlers *none = NULL;
        (void)none;
        ex_ui_set_focus(g_ui, list);
        ex_list_select(list, 2);
        key(EX_KEY_ENTER, 0);
        CHECK(F.selected_from > 0);
    }
    ex_features_set(features, "footnotes", 1);                          /* off until the user turns it on */
    ex_panels_show(F.p, "footnotes");
    list = find(root, EX_WIDGET_LIST, "Footnotes");
    CHECK(list && wait_rows(list, 1, 3000) && has_row(list, "The footnote."));

    /* bookmarks: a command adds the open note; the list shows it; it follows a rename */
    CHECK(ex_commands_run(commands, "bookmarks.bookmark") == 0);
    ex_panels_show(F.p, "bookmarks");
    list = find(root, EX_WIDGET_LIST, "Bookmarks");
    pump(100);
    CHECK(list && wait_rows(list, 1, 1000) && has_row(list, "Alpha"));

    /* link suggestions for [[ */
    {
        ExLinkSuggestion s[8];
        size_t n = ex_panels_suggest_links(F.p, "alph", s, 8);
        CHECK(n >= 1 && !strcmp(s[0].insert, "Alpha"));
        n = ex_panels_suggest_links(F.p, "first", s, 8);
        CHECK(n >= 1 && !strcmp(s[0].insert, "Alpha|First"));
        n = ex_panels_suggest_links(F.p, "Alpha#", s, 8);
        CHECK(n == 3 && !strcmp(s[1].insert, "Alpha#Details"));
        n = ex_panels_suggest_links(F.p, "Alpha#^", s, 8);
        CHECK(n == 1 && !strcmp(s[0].insert, "Alpha#^blk1"));
        n = ex_panels_suggest_links(F.p, "#Sec", s, 8);
        CHECK(n == 1 && !strcmp(s[0].insert, "#Second"));
        CHECK(n == 1 && s[0].kind == 3 && !strcmp(s[0].sub, "#Second"));   /* a heading of this very note: written as use_wikilinks asks (ISSUES 119 i) */
    }

    /* the quick switcher: fuzzy match, Enter opens, Enter on an unmatched name creates */
    ex_panels_open_switcher(F.p);
    CHECK(ex_panels_modal(F.p));
    type("dn");
    pump(60);
    list = find(ex_panels_overlay(F.p), EX_WIDGET_LIST, "Notes");
    CHECK(list && ex_list_count(list) >= 2 && !strcmp(ex_list_row(list, 0)->text, "Daily notes"));
    key(EX_KEY_ENTER, 0);
    CHECK(!ex_panels_modal(F.p) && !strcmp(F.opened, "Daily notes.md"));
    ex_panels_open_switcher(F.p);
    type("Brand new idea");
    pump(60);
    key(EX_KEY_ENTER, 0);
    CHECK(!ex_panels_modal(F.p) && !strcmp(F.opened, "Brand new idea.md"));
    ex_panels_open_switcher(F.p);
    type("bad#name");
    pump(60);
    key(EX_KEY_ENTER, 0);
    CHECK(ex_panels_modal(F.p));                                         /* refused: the dialog stays */
    key(EX_KEY_ESCAPE, 0);
    CHECK(!ex_panels_modal(F.p));

    /* the command palette */
    ex_panels_open_palette(F.p);
    type("open today");
    pump(60);
    list = find(ex_panels_overlay(F.p), EX_WIDGET_LIST, "Commands");
    CHECK(list && ex_list_count(list) >= 1 && strstr(ex_list_row(list, 0)->text, "Open today"));
    key(EX_KEY_SPACE, EX_MOD_PRIMARY);                                   /* pin it */
    CHECK(strstr(ex_settings_get(settings, "command_palette", "pinned"), "daily-notes.open-today-s-daily-note") != NULL);
    key(EX_KEY_ESCAPE, 0);
    ex_panels_open_palette(F.p);
    pump(60);
    list = find(ex_panels_overlay(F.p), EX_WIDGET_LIST, "Commands");
    CHECK(list && ex_list_count(list) == ex_commands_count(commands) && strstr(ex_list_row(list, 0)->detail ? ex_list_row(list, 0)->detail : "", "pinned") != NULL);
    key(EX_KEY_ESCAPE, 0);

    /* reading mode: a query block shows its results */
    { const char *q = "# Q\n\n```query\ntag:#work\n```\n\nafter\n"; ex_panels_expand_queries(F.p, "Q.md", q, strlen(q)); }
    pump(800);
    CHECK(strstr(g_expanded, "- [[Alpha]]") && strstr(g_expanded, "- [[Beta]]") && !strstr(g_expanded, "```query") && strstr(g_expanded, "after"));

    /* the Link action of an unlinked mention */
    snprintf(F.active, sizeof F.active, "Alpha.md");
    ex_panels_show(F.p, "backlinks");
    ex_ui_layout(g_ui, root, 1000, 700);
    {
        ExWidget *unl = find(root, EX_WIDGET_LIST, "Unlinked mentions");
        CHECK(unl && unl->h > 20);
        if (unl && ex_list_count(unl) >= 2) {
            float rh = ex_list_row_height(unl);
            ex_list_mouse(g_ui, unl, EX_MOUSE_DOWN, unl->x + unl->w - 8, unl->y + rh * 1.5f, 1);      /* the "Link" button of the first mention */
            pump(1000);
            t = ex_platform_read_file(V "/Beta.md", NULL);
            CHECK(t && strstr(t, "Mentions [[Alpha]] without a link") != NULL);
            free(t);
        }
    }

    /* the backlinks at the bottom of the note */
    ex_settings_set_bool(settings, "backlinks", "show_at_bottom", 1);
    pump(300);
    CHECK(!ex_panels_bottom(F.p)->hidden);
    list = find(ex_panels_bottom(F.p), EX_WIDGET_LIST, "Backlinks in the note");
    CHECK(list && wait_rows(list, 1, 2000));
    ex_settings_set_bool(settings, "backlinks", "show_at_bottom", 0);
    pump(100);
    CHECK(ex_panels_bottom(F.p)->hidden);

    /* the page preview: only with Ctrl held (the setting), after a pause, and gone when the pointer leaves */
    ex_ui_layout(g_ui, root, 1000, 700);
    list = find(root, EX_WIDGET_LIST, "Linked mentions");
    CHECK(list && ex_list_count(list) >= 1);
    if (list && ex_list_count(list) >= 1) {
        float x = list->x + 30, y = list->y + ex_list_row_height(list) * 0.5f;
        ex_panels_pointer(F.p, root, x, y, 0);
        pump(700);
        CHECK(ex_panels_overlay(F.p) == NULL);
        ex_panels_pointer(F.p, root, x, y, 1);
        pump(1200);
        CHECK(ex_panels_overlay(F.p) != NULL && !ex_panels_modal(F.p));
        ex_panels_pointer(F.p, root, 5, 5, 1);
        CHECK(ex_panels_overlay(F.p) == NULL);
    }

    /* outline: dragging a heading to another place reorders the sections of the note */
    ex_panels_show(F.p, "outline");
    ex_ui_layout(g_ui, root, 1000, 700);
    list = find(root, EX_WIDGET_LIST, "Outline");
    CHECK(list && wait_rows(list, 3, 2000));
    if (list && ex_list_count(list) == 3) {
        float rh = ex_list_row_height(list);
        ex_list_mouse(g_ui, list, EX_MOUSE_DOWN, list->x + 40, list->y + rh * 2.5f, 1);
        ex_list_mouse(g_ui, list, EX_MOUSE_DRAG, list->x + 40, list->y + rh * 0.1f, 1);
        ex_list_mouse(g_ui, list, EX_MOUSE_UP, list->x + 40, list->y + rh * 0.1f, 1);
        CHECK(F.replaced && strstr(F.replaced, "# Second") && strstr(F.replaced, "# Alpha") && strstr(F.replaced, "# Second") < strstr(F.replaced, "# Alpha"));
        CHECK(F.replaced && strncmp(F.replaced, "---\ntags: [work]", 16) == 0);                  /* the properties stay at the top */
        ex_panels_update(F.p);
    }
    /* put the note back as it was (the fake host wrote it to disk) */
    put("Alpha.md", "---\ntags: [work]\nstatus: active\naliases: [First]\n---\n# Alpha\n\nSee [[Beta]] and [[Missing note]]. #project/x\n\n## Details\n\nText with a note[^a] ^blk1\n\n# Second\n\nMore.\n\n[^a]: The footnote.\n");

    /* saved searches: Save asks for a name, the saved search is listed, a click runs it again */
    ex_panels_search_for(F.p, "tag:#work");
    pump(500);
    {
        ExWidget *save = find(root, EX_WIDGET_BUTTON, "Save this search"), *saved = find(root, EX_WIDGET_LIST, "Saved searches");
        CHECK(save && saved);
        if (save) save->on_click(save, save->on_click_user);
        CHECK(ex_panels_modal(F.p));
        key(EX_KEY_END, 0);
        type("Work notes");
        key(EX_KEY_ENTER, 0);
        pump(300);
        CHECK(!ex_panels_modal(F.p) && saved && ex_list_count(saved) == 1 && !strcmp(ex_list_row(saved, 0)->text, "Work notes"));
        ex_panels_search_for(F.p, "something else");
        pump(400);
        ex_ui_layout(g_ui, root, 1000, 700);
        if (saved && ex_list_count(saved) == 1) {
            ex_list_mouse(g_ui, saved, EX_MOUSE_DOWN, saved->x + 20, saved->y + ex_list_row_height(saved) * 0.5f, 1);       /* one click */
            pump(500);
            CHECK(!strcmp(ex_ws_search_text(ws), "tag:#work"));
        }
        {
            ExSavedQueries *q = ex_saved_queries_load(V);
            CHECK(q && ex_saved_queries_count(q) == 1 && !strcmp(ex_saved_queries_get(q, 0)->text, "tag:#work"));
            ex_saved_queries_free(q);
        }
    }
    /* the search options */
    {
        ExWidget *collapse = find(root, EX_WIDGET_BUTTON, "Collapse results"), *sort = find(root, EX_WIDGET_BUTTON, "Sort order");
        size_t before;
        list = find(root, EX_WIDGET_LIST, "Search results");
        ex_panels_search_for(F.p, "beta");
        pump(500);
        before = list ? ex_list_count(list) : 0;
        if (collapse) collapse->on_click(collapse, collapse->on_click_user);
        CHECK(list && ex_list_count(list) < before && ex_list_count(list) >= 2);
        if (collapse) collapse->on_click(collapse, collapse->on_click_user);
        CHECK(list && ex_list_count(list) == before);
        CHECK(sort && !strcmp(sort->text, "A to Z"));
        if (sort) sort->on_click(sort, sort->on_click_user);
        CHECK(sort && !strcmp(sort->text, "Z to A"));
    }

    /* bookmarks: a group, a bookmark inside it */
    ex_panels_show(F.p, "bookmarks");
    {
        ExWidget *group = find(root, EX_WIDGET_BUTTON, "New bookmark group"), *add = find(root, EX_WIDGET_BUTTON, "Bookmark the current note");
        list = find(root, EX_WIDGET_LIST, "Bookmarks");
        if (group) group->on_click(group, group->on_click_user);
        CHECK(ex_panels_modal(F.p));
        type("Reading");
        key(EX_KEY_ENTER, 0);
        CHECK(list && has_row(list, "Reading"));
        if (list) {
            size_t i;
            for (i = 0; i < ex_list_count(list); i++) if (!strcmp(ex_list_row(list, i)->text, "Reading")) ex_list_select(list, i);
            if (add) add->on_click(add, add->on_click_user);
            CHECK(ex_list_count(list) >= 3);
            for (i = 0; i < ex_list_count(list); i++) if (ex_list_row(list, i)->indent == 1 && !strcmp(ex_list_row(list, i)->text, "Alpha")) break;
            CHECK(i < ex_list_count(list));
        }
    }

    /* renaming a property in every note, from the properties pane */
    ex_panels_show(F.p, "properties");
    list = find(root, EX_WIDGET_LIST, "Properties");
    pump(300);
    {
        ExWidget *rn = find(root, EX_WIDGET_BUTTON, "Rename the selected property in every note");
        size_t i;
        for (i = 0; list && i < ex_list_count(list); i++) if (!strcmp(ex_list_row(list, i)->text, "status")) ex_list_select(list, i);
        if (rn) rn->on_click(rn, rn->on_click_user);
        CHECK(ex_panels_modal(F.p));
        key(EX_KEY_END, 0);
        type("state");
        key(EX_KEY_ENTER, 0);
        pump(800);
        t = ex_platform_read_file(V "/Gamma.md", NULL);
        CHECK(t && strstr(t, "state: waiting") && !strstr(t, "status:"));
        free(t);
        t = ex_platform_read_file(V "/Alpha.md", NULL);
        CHECK(t && strstr(t, "state: active"));
        free(t);
    }

    /* renaming Beta with the defaults (2026-12-10: auto_update_links on, link_update automatic): no question, the links follow */
    ex_panels_rename_file(F.p, "Beta.md");
    CHECK(ex_panels_modal(F.p));
    key(EX_KEY_END, 0);                                                  /* the name is selected: typing replaces it */
    type("Beta first");
    key(EX_KEY_ENTER, 0);
    pump(800);
    CHECK(!ex_panels_modal(F.p));                                        /* nothing is asked */
    CHECK(F.moved == 1 && !strcmp(F.moved_to, "Beta first.md"));
    t = ex_platform_read_file(V "/Alpha.md", NULL);
    CHECK(t && strstr(t, "[[Beta first]]") && !strstr(t, "[[Beta]]"));
    free(t);
    /* link_update = ask, chosen: the question, then the update */
    ex_settings_set(settings, "files", "link_update", "ask");
    ex_panels_rename_file(F.p, "Beta first.md");
    CHECK(ex_panels_modal(F.p));
    key(EX_KEY_END, 0);
    type("Beta renamed");
    key(EX_KEY_ENTER, 0);
    pump(400);
    CHECK(ex_panels_modal(F.p));                                         /* the confirmation */
    {
        ExWidget *yes = find(ex_panels_overlay(F.p), EX_WIDGET_BUTTON, "Update links");
        CHECK(yes != NULL);
        if (yes) yes->on_click(yes, yes->on_click_user);
    }
    pump(800);
    CHECK(F.moved == 2 && !strcmp(F.moved_to, "Beta renamed.md"));
    t = ex_platform_read_file(V "/Alpha.md", NULL);
    CHECK(t && strstr(t, "[[Beta renamed]]") && !strstr(t, "[[Beta first]]"));
    free(t);
    /* the switch off: the note is renamed and no link is touched, whatever link_update says */
    ex_settings_set(settings, "files", "link_update", "automatic");
    ex_settings_set_bool(settings, "files", "auto_update_links", 0);
    ex_panels_rename_file(F.p, "Beta renamed.md");
    key(EX_KEY_END, 0);
    type("Beta off");
    key(EX_KEY_ENTER, 0);
    pump(800);
    CHECK(!ex_panels_modal(F.p) && F.moved == 3 && !strcmp(F.moved_to, "Beta off.md"));
    t = ex_platform_read_file(V "/Alpha.md", NULL);
    CHECK(t && strstr(t, "[[Beta renamed]]"));
    free(t);
    ex_settings_set_bool(settings, "files", "auto_update_links", 1);
    t = ex_platform_read_file(V "/Gamma.md", NULL);
    CHECK(t && strstr(t, "Plain note about Beta, not linked."));        /* a mention without a link is not a link */
    free(t);

    /* renaming the OPEN note: the host closes it and frees its path inside the frame that handles the plan; the frame must ask for the path afterwards (ISSUES 126: it kept the pointer
       from before and read freed memory, a heap-use-after-free that only ASan sees; the case fails under ASan with the old order) */
    {
        const char *solo = "Nothing links here.\n";
        int before = F.moved;
        CHECK(ex_platform_write_file_atomic(V "/Solo.md", solo, strlen(solo)) == 0);
        snprintf(F.active, sizeof F.active, "Solo.md");
        ex_panels_update(F.p);                                           /* the panels see Solo.md as the open note */
        ex_panels_rename_file(F.p, "Solo.md");
        CHECK(ex_panels_modal(F.p));
        key(EX_KEY_END, 0);
        type("Solo moved");
        key(EX_KEY_ENTER, 0);
        pump(800);
        CHECK(F.moved == before + 1 && !strcmp(F.moved_to, "Solo moved.md") && !strcmp(F.active, "Solo moved.md"));
        snprintf(F.active, sizeof F.active, "Alpha.md");
        ex_panels_update(F.p);
    }

    /* sub-slice 4d: the explorer menu and its actions, delete, drag and drop, previews, "](" suggestions, the properties of the note */
    put("Doomed.md", "Delete me.\n");
    put("Mover.md", "# Mover\n\nNobody links here.\n");
    put("Box/Inside.md", "# Inside\n");
    {
        ExVaultOptions vo;
        ex_vault_get_options(F.vault, &vo); vo.trash_mode = EX_TRASH_PERMANENT; ex_vault_set_options(F.vault, &vo);
    }
    ex_vault_rescan(F.vault);
    ex_panels_tree_changed(F.p);
    pump(600);
    ex_panels_file_menu(F.p, "Doomed.md");
    CHECK(ex_panels_modal(F.p));
    {   ExWidget *ov = ex_panels_overlay(F.p);
        CHECK(menu_has(ov, "Rename...") && menu_has(ov, "Move to folder...") && menu_has(ov, "Delete") && menu_has(ov, "Show in file manager") && menu_has(ov, "Make a copy") && menu_has(ov, "Copy path") && !menu_has(ov, "New folder in this folder"));
    }
    pick(ex_panels_overlay(F.p), "Doomed.md", "Copy path");
    CHECK(ex_panels_modal(F.p) && menu_has(ex_panels_overlay(F.p), "Path from the vault folder"));       /* the submenu */
    pick(ex_panels_overlay(F.p), "", "Path from the vault folder");
    CHECK(!ex_panels_modal(F.p) && F.fileop == EX_FILEOP_COPY_REL && !strcmp(F.fop_path, "Doomed.md"));
    ex_panels_file_menu(F.p, "Box");
    CHECK(menu_has(ex_panels_overlay(F.p), "New note in this folder") && menu_has(ex_panels_overlay(F.p), "New folder in this folder"));
    pick(ex_panels_overlay(F.p), "Box", "New note in this folder");
    CHECK(!strcmp(F.opened, "Box/Untitled.md"));
    ex_panels_file_menu(F.p, "Box");
    pick(ex_panels_overlay(F.p), "Box", "New folder in this folder");
    CHECK(ex_panels_modal(F.p));
    type("Inner");
    key(EX_KEY_ENTER, 0);
    CHECK(F.fileop == EX_FILEOP_NEW_FOLDER && !strcmp(F.fop_path, "Box") && !strcmp(F.fop_arg, "Inner"));
    ex_panels_file_menu(F.p, "");
    CHECK(menu_has(ex_panels_overlay(F.p), "New note in this folder") && !menu_has(ex_panels_overlay(F.p), "Rename...") && !menu_has(ex_panels_overlay(F.p), "Delete"));
    ex_panels_close_dialog(F.p);
    /* delete: it asks first (files.confirm_delete), and the file is gone after the answer */
    ex_panels_file_menu(F.p, "Doomed.md");
    pick(ex_panels_overlay(F.p), "Doomed.md", "Delete");
    CHECK(ex_panels_modal(F.p));
    {
        ExWidget *del = find(ex_panels_overlay(F.p), EX_WIDGET_BUTTON, "Delete"), *no = find(ex_panels_overlay(F.p), EX_WIDGET_BUTTON, "Cancel");
        ExPathInfo pi2;
        CHECK(del && no);
        if (no) no->on_click(no, no->on_click_user);
        CHECK(ex_platform_path_info(V "/Doomed.md", &pi2) == 0);                 /* cancelled: still there */
        ex_panels_file_menu(F.p, "Doomed.md");
        pick(ex_panels_overlay(F.p), "Doomed.md", "Delete");
        del = find(ex_panels_overlay(F.p), EX_WIDGET_BUTTON, "Delete");
        if (del) del->on_click(del, del->on_click_user);
        pump(1500);                                                                  /* a note's attachments are looked for on the service thread first (W8) */
        CHECK(ex_platform_path_info(V "/Doomed.md", &pi2) != 0);
    }
    /* W8: deleting a note and the attachments only it used (delete_attachments: never, always, ask with its three answers; shared files and files a canvas mentions stay) */
    {
        static const char *const modes[] = { "never", "always", "ask", "ask", "ask" };
        static const char *const answers[] = { "", "", "Delete them too", "Keep them", "Cancel" };
        int k;
        for (k = 0; k < 5; k++) {
            ExPathInfo pi;
            int note_gone, snap_gone, shared_gone, held_gone;
            put("Gallery.md", "# Gallery\n\n![[snap.png]]\n![[shared.png]]\n![[held.png]]\n");
            put("Elsewhere.md", "![[shared.png]]\n");
            put("Board.canvas", "{\"nodes\":[{\"id\":\"a\",\"type\":\"file\",\"file\":\"held.png\",\"x\":0,\"y\":0,\"width\":100,\"height\":100}],\"edges\":[]}");
            put("snap.png", "snap"); put("shared.png", "shared"); put("held.png", "held");
            ex_vault_rescan(F.vault);
            ex_panels_tree_changed(F.p);
            pump(1500);
            ex_settings_set(settings, "files", "delete_attachments", modes[k]);
            ex_panels_file_menu(F.p, "Gallery.md");
            pick(ex_panels_overlay(F.p), "Gallery.md", "Delete");
            {
                ExWidget *del = find(ex_panels_overlay(F.p), EX_WIDGET_BUTTON, "Delete");
                CHECK(del != NULL);
                if (del) del->on_click(del, del->on_click_user);
            }
            pump(1500);
            if (answers[k][0]) {
                ExWidget *ans = find(ex_panels_overlay(F.p), EX_WIDGET_BUTTON, answers[k]);
                CHECK(ans != NULL && ex_panels_modal(F.p));
                if (ans) ans->on_click(ans, ans->on_click_user);
                pump(300);
            }
            note_gone = ex_platform_path_info(V "/Gallery.md", &pi) != 0;
            snap_gone = ex_platform_path_info(V "/snap.png", &pi) != 0;
            shared_gone = ex_platform_path_info(V "/shared.png", &pi) != 0;
            held_gone = ex_platform_path_info(V "/held.png", &pi) != 0;
            if (k == 0) CHECK(note_gone && !snap_gone);                              /* never: only the note */
            if (k == 1) CHECK(note_gone && snap_gone);                               /* always: the note and its own picture */
            if (k == 2) CHECK(note_gone && snap_gone);                               /* ask, delete them too */
            if (k == 3) CHECK(note_gone && !snap_gone);                              /* ask, keep them */
            if (k == 4) CHECK(!note_gone && !snap_gone);                             /* ask, cancel: nothing */
            CHECK(!shared_gone && !held_gone);                                       /* a file another note links, or a canvas names, is never deleted here */
            ex_panels_close_dialog(F.p);
            ex_platform_remove_tree(V "/Gallery.md"); ex_platform_remove_tree(V "/snap.png");
        }
        ex_platform_remove_tree(V "/Elsewhere.md"); ex_platform_remove_tree(V "/shared.png"); ex_platform_remove_tree(V "/held.png"); ex_platform_remove_tree(V "/Board.canvas");
        ex_settings_set(settings, "files", "delete_attachments", "ask");
        ex_vault_rescan(F.vault);
        ex_panels_tree_changed(F.p);
        pump(300);
    }
    /* the context menu: a right click on a row of the tree */
    ex_panels_show(F.p, "files");
    ex_ui_layout(g_ui, root, 1000, 700);
    {
        float y = row_y(tree, "Mover.md");
        CHECK(y > 0);
        if (y > 0) {
            CHECK(ex_panels_context_menu(F.p, root, tree->x + 40, y) == 1);
            CHECK(ex_panels_modal(F.p) && menu_has(ex_panels_overlay(F.p), "Rename..."));
            ex_panels_close_dialog(F.p);
        }
    }
    /* the context menu of text (W3): spelling, links, cut and paste, in an editor, a field and the reading view */
    {
        static const char *text = "The cat sat\nthe teh and wrold word\nSee [[Alpha#Details]] now\nlast\n";
        ExRenderer *rr = ex_ui_renderer(g_ui);
        ExWidget *eroot = ex_widget_box(g_ui, 1, "text root"), *ed = NULL, *ov;
        ExDoc *doc = ex_doc_create(text, strlen(text));
        ExEditorMenuHost mh;
        ExClipboard cb;
        float x, y;
        char *now;
        size_t teh = strstr(text, "teh") - text, wrold = strstr(text, "wrold") - text, link = strstr(text, "[[Alpha") - text, cat = strstr(text, "cat") - text;
        eroot->width = ex_size_px(g_ui, 700); eroot->height = ex_size_px(g_ui, 360);
        ed = ex_widget_editor(g_ui, doc, "Note text");
        ed->width = ex_size_grow(); ed->height = ex_size_grow();
        ex_widget_add(eroot, ed);
        ex_editor_set_mode(ed->editor, EX_EDITOR_SOURCE);
        M.spell = ex_spell_create_en_us();
        ex_editor_set_spell(ed->editor, M.spell);
        memset(&cb, 0, sizeof cb);
        cb.get = m_clip_get; cb.set = m_clip_set; cb.has = m_clip_has; cb.user = NULL;
        ex_editor_set_clipboard(ed->editor, &cb);
        memset(&mh, 0, sizeof mh);
        mh.suggest = m_suggest; mh.spell_word = m_spell; mh.open_link = m_open; mh.copy_text = m_copy; mh.edit_note = m_edit;
        ex_panels_set_editor_menu_host(F.p, &mh);
        ex_ui_set_focus(g_ui, ed);
        menu_frame(eroot); menu_frame(eroot);

        /* a right click on a misspelled word: its suggestions, then Add and Ignore, then the edit group; no Cut or Copy without a selection */
        at_offset(ed, rr, teh + 1, &x, &y);
        ex_doc_set_caret(doc, 0);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        ov = ex_panels_overlay(F.p);
        CHECK(ex_panels_modal(F.p) && !strcmp(M.suggest_for, "teh"));
        CHECK(menu_has(ov, "the") && menu_has(ov, "Add to dictionary") && menu_has(ov, "Ignore") && !menu_has(ov, "Paste") && !menu_has(ov, "Paste as plain text") && menu_has(ov, "Select all"));   /* an empty clipboard: no Paste (ISSUES 100) */
        CHECK(!menu_has(ov, "Cut") && !menu_has(ov, "Copy") && !menu_has(ov, "Open link"));
        CHECK(ex_ui_focus(g_ui) != NULL);
        {   /* the menu is in the accessibility tree: a button with the entry's label for each entry */
            ExA11yTree *t = ex_a11y_create();
            ExA11yInfo in;
            ExWidget *b = find(ov, EX_WIDGET_BUTTON, "Add to dictionary");
            CHECK(t && ex_ui_a11y_sync(g_ui, ov, t) == 0 && b && ex_a11y_get(t, b->id, &in) == 0 && in.role == EX_A11Y_BUTTON && !strcmp(in.name, "Add to dictionary"));
            ex_a11y_free(t);
        }
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 0);               /* one menu at a time: a dialog is open */
        ex_panels_close_dialog(F.p);
        {   /* ISSUES 100: a suggestion cut with an ellipsis to fit the menu keeps its whole text as its accessible name */
            ExWidget *lb;
            M.long_sug = 1;
            CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
            lb = ex_widget_find_name(ex_panels_overlay(F.p), LONG_SUG);
            CHECK(lb && lb->type == EX_WIDGET_BUTTON && lb->text && strcmp(lb->text, LONG_SUG) != 0 && strstr(lb->text, "\xE2\x80\xA6") != NULL);
            M.long_sug = 0;
            ex_panels_close_dialog(F.p);
        }
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        ov = ex_panels_overlay(F.p);
        CHECK(ex_doc_sel(doc, 0).head == teh + 1 && ex_doc_sel(doc, 0).anchor == teh + 1);   /* the click put the caret in the word */
        pick(ov, "", "the");
        now = doc_text(doc);
        CHECK(now && strstr(now, "the the and wrold word") != NULL);               /* one suggestion replaced the word */
        free(now);
        CHECK(!ex_panels_modal(F.p) && ex_ui_focus(g_ui) == ed);
        CHECK(ex_doc_undo(doc));
        now = doc_text(doc);
        CHECK(now && !strcmp(now, text));                                          /* as one undo step */
        free(now);

        /* Add to dictionary and Ignore tell the application; nothing else changes */
        menu_frame(eroot);
        at_offset(ed, rr, wrold + 2, &x, &y);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        pick(ex_panels_overlay(F.p), "", "Add to dictionary");
        CHECK(M.adds == 1 && !strcmp(M.added, "wrold"));
        at_offset(ed, rr, wrold + 2, &x, &y);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        pick(ex_panels_overlay(F.p), "", "Ignore");
        CHECK(M.ignores == 1 && !strcmp(M.added, "wrold"));
        now = doc_text(doc);
        CHECK(now && !strcmp(now, text));
        free(now);

        /* a link: Open link and Copy link, nothing else of the link group elsewhere */
        at_offset(ed, rr, link + 4, &x, &y);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        ov = ex_panels_overlay(F.p);
        CHECK(menu_has(ov, "Open link") && menu_has(ov, "Copy link") && !menu_has(ov, "Add to dictionary"));
        pick(ov, "", "Copy link");
        CHECK(!strcmp(M.copied, "Alpha#Details"));
        at_offset(ed, rr, link + 4, &x, &y);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        pick(ex_panels_overlay(F.p), "", "Open link");
        CHECK(M.opens == 1 && !strcmp(M.opened, "Alpha#Details") && !strcmp(M.heading, "Details"));

        /* a selection: a click inside keeps it and offers Cut and Copy; Cut and Paste go through the clipboard; a click outside makes a caret */
        { ExSel sel; sel.anchor = cat; sel.head = cat + 3; ex_doc_set_selections(doc, &sel, 1); }
        at_offset(ed, rr, cat + 1, &x, &y);
        { ExSel sel; sel.anchor = cat; sel.head = cat + 3; ex_doc_set_selections(doc, &sel, 1); }
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        ov = ex_panels_overlay(F.p);
        CHECK(menu_has(ov, "Cut") && menu_has(ov, "Copy") && ex_doc_sel(doc, 0).anchor == cat && ex_doc_sel(doc, 0).head == cat + 3);
        pick(ov, "", "Cut");
        now = doc_text(doc);
        CHECK(!strcmp(M.clip, "cat") && now && strstr(now, "The  sat") != NULL);
        free(now);
        at_offset(ed, rr, cat, &x, &y);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        pick(ex_panels_overlay(F.p), "", "Paste");
        now = doc_text(doc);
        CHECK(now && strstr(now, "The cat sat") != NULL);
        free(now);
        { ExSel sel; sel.anchor = cat; sel.head = cat + 3; ex_doc_set_selections(doc, &sel, 1); }
        at_offset(ed, rr, wrold, &x, &y);
        { ExSel sel; sel.anchor = cat; sel.head = cat + 3; ex_doc_set_selections(doc, &sel, 1); }
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        CHECK(ex_doc_sel_count(doc) == 1 && ex_doc_sel(doc, 0).anchor == ex_doc_sel(doc, 0).head);   /* outside the selection: it became a caret there */
        pick(ex_panels_overlay(F.p), "", "Select all");
        CHECK(ex_doc_sel(doc, 0).anchor == 0 && ex_doc_sel(doc, 0).head == ex_buffer_size(ex_doc_buffer(doc)));

        /* from the keyboard: at the caret, nothing moves */
        ex_doc_set_caret(doc, teh + 1);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, 0, 0, 0) == 1);
        ov = ex_panels_overlay(F.p);
        CHECK(menu_has(ov, "Add to dictionary") && ex_doc_sel(doc, 0).head == teh + 1);
        ex_panels_close_dialog(F.p);

        /* a read-only editor: no suggestions, no Cut or Paste */
        ex_editor_set_readonly(ed->editor, 1);
        at_offset(ed, rr, teh + 1, &x, &y);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        ov = ex_panels_overlay(F.p);
        CHECK(!menu_has(ov, "the") && !menu_has(ov, "Paste") && !menu_has(ov, "Cut") && menu_has(ov, "Select all"));
        ex_panels_close_dialog(F.p);
        ex_editor_set_readonly(ed->editor, 0);

        /* tables (ISSUES 134): in a table the menu offers its row and column entries, elsewhere in a note it offers Insert table; a plain field offers neither */
        {
            static const char *tbl = "\n| a | b |\n| --- | --- |\n| 1 | 2 |\n";
            ExChange tc;
            ExSel tafter;
            size_t tend = ex_buffer_size(ex_doc_buffer(doc)), cell, lines = 0, k;
            tc.offset = tend; tc.remove_len = 0; tc.text = tbl; tc.text_len = strlen(tbl);
            tafter.anchor = tafter.head = tend + strlen(tbl);
            ex_doc_apply(doc, &tc, 1, 0, &tafter, 1);
            menu_frame(eroot); menu_frame(eroot);
            now = doc_text(doc);
            cell = (size_t)(strstr(now, "| 1 |") - now) + 2;
            free(now);
            at_offset(ed, rr, cell, &x, &y);
            CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
            ov = ex_panels_overlay(F.p);
            CHECK(menu_has(ov, "Add row below") && menu_has(ov, "Add column to the right") && menu_has(ov, "Delete row") && menu_has(ov, "Delete column") && !menu_has(ov, "Insert table"));
            pick(ov, "", "Add row below");
            now = doc_text(doc);
            for (k = 0; now && now[k]; k++) if (now[k] == '\n' && now[k + 1] == '|') lines++;
            lines += now && now[0] == '|';
            CHECK(lines == 4);                                                       /* the header, the delimiter row and two body rows */
            free(now);
            /* the spreadsheet's entries: add above and left, and the Row and Column submenus (move, duplicate, align) */
            at_offset(ed, rr, cell, &x, &y);
            CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
            ov = ex_panels_overlay(F.p);
            CHECK(menu_has(ov, "Add row above") && menu_has(ov, "Add column to the left") && menu_has(ov, "Row") && menu_has(ov, "Column"));
            pick(ov, "", "Column");
            ov = ex_panels_overlay(F.p);
            CHECK(menu_has(ov, "Align center") && menu_has(ov, "Duplicate column") && menu_has(ov, "Move column right") && !menu_has(ov, "Move column left") && !menu_has(ov, "Add row below"));
            pick(ov, "", "Align center");
            now = doc_text(doc);
            CHECK(now && strstr(now, "\n| :-: | --- |\n") != NULL);                         /* the first column is centred */
            free(now);
            at_offset(ed, rr, cell, &x, &y);
            CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
            pick(ex_panels_overlay(F.p), "", "Row");
            ov = ex_panels_overlay(F.p);
            CHECK(menu_has(ov, "Duplicate row") && menu_has(ov, "Move row down") && !menu_has(ov, "Align center"));
            ex_panels_close_dialog(F.p);
            /* ISSUES 100: the Format submenu makes the selected word bold, as the command does; one undo takes it back */
            at_offset(ed, rr, cat + 1, &x, &y);                                     /* (it puts the caret there) */
            { ExSel ws; ws.anchor = cat; ws.head = cat + 3; ex_doc_set_selections(doc, &ws, 1); }
            menu_frame(eroot);
            CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
            ov = ex_panels_overlay(F.p);
            CHECK(menu_has(ov, "Format"));
            pick(ov, "", "Format");
            ov = ex_panels_overlay(F.p);
            CHECK(menu_has(ov, "Bold") && menu_has(ov, "Italic") && menu_has(ov, "Clear formatting"));
            pick(ov, "", "Bold");
            now = doc_text(doc);
            CHECK(now && strstr(now, "**cat**") != NULL);
            free(now);
            CHECK(ex_doc_undo(doc));
            now = doc_text(doc);
            CHECK(now && strstr(now, "**cat**") == NULL && strstr(now, "cat") != NULL);
            free(now);
            menu_frame(eroot); menu_frame(eroot);
            at_offset(ed, rr, cat + 1, &x, &y);
            CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
            ov = ex_panels_overlay(F.p);
            CHECK(menu_has(ov, "Insert table") && !menu_has(ov, "Add row below") && !menu_has(ov, "Delete row"));
            pick(ov, "", "Insert table");
            now = doc_text(doc);
            CHECK(now && strstr(now, "|---|---|") != NULL);                          /* the same text as the command of the palette */
            free(now);
            ex_editor_set_readonly(ed->editor, 1);                                  /* a note that cannot be edited: neither */
            at_offset(ed, rr, cat + 1, &x, &y);
            CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
            CHECK(!menu_has(ex_panels_overlay(F.p), "Insert table"));
            ex_panels_close_dialog(F.p);
            ex_editor_set_readonly(ed->editor, 0);
        }

        /* a plain field (or the title): the edit group only, no spelling or link entries */
        ex_editor_set_mode(ed->editor, EX_EDITOR_PLAIN);
        ex_editor_set_spell(ed->editor, NULL);
        menu_frame(eroot); menu_frame(eroot);
        at_offset(ed, rr, link + 4, &x, &y);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        ov = ex_panels_overlay(F.p);
        CHECK(menu_has(ov, "Paste") && menu_has(ov, "Select all") && !menu_has(ov, "Open link") && !menu_has(ov, "Add to dictionary") && !menu_has(ov, "Insert table") && !menu_has(ov, "Format"));
        ex_panels_close_dialog(F.p);

        /* the reading view: link entries on a link, and Edit this note */
        {
            static const char *page = "# Page\n\nSee [[Beta]] for more words.\n";
            ExWidget *rv = ex_widget_reading(g_ui, page, strlen(page), "Reading");
            char tgt[200];
            float px, py, fx = -1, fy = -1;
            rv->width = ex_size_grow(); rv->height = ex_size_grow();
            ex_widget_add(eroot, rv);
            ed->hidden = 1;
            menu_frame(eroot); menu_frame(eroot);
            for (py = rv->y; py < rv->y + rv->h && fx < 0; py += 3) for (px = rv->x; px < rv->x + rv->w; px += 3) if (ex_reading_internal_link_at(rv, px, py, tgt, sizeof tgt)) { fx = px; fy = py; break; }
            CHECK(fx >= 0);
            if (fx >= 0) {
                CHECK(ex_panels_editor_menu(F.p, eroot, rv, fx, fy, 1) == 1);
                ov = ex_panels_overlay(F.p);
                CHECK(menu_has(ov, "Open link") && menu_has(ov, "Copy link") && menu_has(ov, "Edit this note"));
                pick(ov, "", "Copy link");
                CHECK(!strcmp(M.copied, "Beta"));
            }
            CHECK(ex_panels_editor_menu(F.p, eroot, rv, 0, 0, 0) == 1);
            ov = ex_panels_overlay(F.p);
            CHECK(!menu_has(ov, "Open link") && menu_has(ov, "Edit this note"));
            pick(ov, "", "Edit this note");
            CHECK(M.edits == 1);
        }
        /* the widget goes away while the menu is open: choosing an entry does nothing and does not crash */
        ed->hidden = 0;
        at_offset(ed, rr, teh + 1, &x, &y);
        CHECK(ex_panels_editor_menu(F.p, eroot, ed, x, y, 1) == 1);
        {
            ExWidget *gone = ed;
            ov = ex_panels_overlay(F.p);
            ex_widget_remove(eroot, gone);
            pick(ov, "", "Select all");
            CHECK(!ex_panels_modal(F.p));
            ex_widget_free(gone);
        }
        ex_widget_free(eroot);
        ex_doc_free(doc);
        ex_spell_free(M.spell);
    }
    /* drag and drop: a note onto a folder moves it (the same flow as Move to folder) */
    {
        float ya = row_y(tree, "Mover.md"), yb = row_y(tree, "Box"), x = tree->x + 60;
        CHECK(ya > 0 && yb > 0);
        if (ya > 0 && yb > 0) {
            int before = F.moved;
            ex_ui_mouse(g_ui, root, EX_MOUSE_DOWN, x, ya, 0, 1);
            ex_ui_mouse(g_ui, root, EX_MOUSE_DRAG, x, (ya + yb) / 2, 0, 1);
            ex_ui_mouse(g_ui, root, EX_MOUSE_DRAG, x, yb, 0, 1);
            CHECK(tree->tree_dragging && tree->tree_drop_row >= 0);
            ex_ui_mouse(g_ui, root, EX_MOUSE_UP, x, yb, 0, 1);
            pump(800);
            CHECK(F.moved == before + 1 && !strcmp(F.moved_from, "Mover.md") && !strcmp(F.moved_to, "Box/Mover.md"));
            CHECK(!tree->tree_dragging);
        }
        /* a click without a drag moves nothing */
        {
            int n0 = F.moved;
            ex_vault_rescan(F.vault);
            ya = row_y(tree, "Alpha.md");
            ex_ui_mouse(g_ui, root, EX_MOUSE_DOWN, x, ya, 0, 1);
            ex_ui_mouse(g_ui, root, EX_MOUSE_UP, x, ya, 0, 1);
            pump(100);
            CHECK(F.moved == n0 && !ex_panels_modal(F.p));
        }
    }
    /* the page preview on a row of the tree (Ctrl held), on an outline row, and on a tab header */
    ex_ui_layout(g_ui, root, 1000, 700);
    {
        float y = row_y(tree, "Alpha.md"), x = tree->x + 60;
        CHECK(y > 0);
        if (y > 0) {
            ex_panels_pointer(F.p, root, x, y, 0);
            pump(700);
            CHECK(ex_panels_overlay(F.p) == NULL);
            ex_panels_pointer(F.p, root, x, y, 1);
            pump(1200);
            CHECK(ex_panels_overlay(F.p) != NULL && !ex_panels_modal(F.p));
            ex_panels_pointer(F.p, root, 5, 5, 1);
            CHECK(ex_panels_overlay(F.p) == NULL);
        }
    }
    snprintf(F.active, sizeof F.active, "Alpha.md");
    ex_panels_show(F.p, "outline");
    ex_ui_layout(g_ui, root, 1000, 700);
    list = find(root, EX_WIDGET_LIST, "Outline");
    CHECK(list && wait_rows(list, 1, 2000));
    if (list && ex_list_count(list) >= 1) {
        float x = list->x + 30, y = list->y + ex_list_row_height(list) * 0.5f;
        ex_panels_pointer(F.p, root, x, y, 1);
        pump(1200);
        CHECK(ex_panels_overlay(F.p) != NULL);
        ex_panels_pointer(F.p, root, 5, 5, 1);
    }
    {
        ExId tab = ex_ws_new_tab(ws, 0, "Alpha.md", "note");
        ExWidget *hdr = ex_widget_button(g_ui, "Alpha", NULL, NULL);
        CHECK(tab != 0 && hdr != NULL);
        if (tab && hdr) {
            hdr->tag = tab; hdr->on_mouse = dummy_mouse; hdr->width = ex_size_px(g_ui, 80); hdr->height = ex_size_px(g_ui, 30);
            ex_widget_add(root, hdr);
            ex_ui_layout(g_ui, root, 1000, 700);
            ex_panels_pointer(F.p, root, hdr->x + 10, hdr->y + 10, 0);
            pump(700);
            CHECK(ex_panels_overlay(F.p) == NULL);
            ex_panels_pointer(F.p, root, hdr->x + 10, hdr->y + 10, 1);
            pump(1200);
            CHECK(ex_panels_overlay(F.p) != NULL);
            ex_panels_pointer(F.p, root, 5, 5, 1);
            ex_ui_release(g_ui, hdr); ex_widget_remove(root, hdr); ex_widget_free(hdr);
            ex_ws_close_tab(ws, tab);
        }
    }
    /* "](" suggestions: paths from the vault, with the characters of an address written %XX */
    {
        ExLinkSuggestion s[8];
        size_t n = ex_panels_suggest_links(F.p, "\002alph", s, 8);
        CHECK(n >= 1 && !strcmp(s[0].insert, "Alpha.md"));
        n = ex_panels_suggest_links(F.p, "\002daily", s, 8);
        CHECK(n >= 1 && !strcmp(s[0].insert, "Daily%20notes.md"));
    }
    {   /* the editor opens the list on "](" and inserts the address and the closing bracket */
        ExDoc *d = ex_doc_create("see [text]", 10);
        ExWidget *ed = ex_widget_editor(g_ui, d, "Test editor");
        char *got;
        size_t gl = 0;
        CHECK(ed && ed->editor);
        if (ed && ed->editor) {
            ed->width = ex_size_px(g_ui, 300); ed->height = ex_size_px(g_ui, 100);
            ex_widget_add(root, ed);
            ex_ui_layout(g_ui, root, 1000, 700);
            ex_ui_draw(g_ui, root, 1);                                           /* the editor takes its font when it is first drawn */
            ex_editor_set_link_suggest(ed->editor, ex_panels_suggest_links, F.p);
            ex_doc_set_caret(d, 10);
            ex_editor_text_input(ed->editor, "(", 1);
            CHECK(ex_editor_link_suggest_open(ed->editor));
            ex_editor_set_link_suggest(ed->editor, ex_panels_suggest_links, F.p);   /* the application sets it again every frame: the list must stay open */
            CHECK(ex_editor_link_suggest_open(ed->editor));
            ex_editor_text_input(ed->editor, "alph", 4);
            CHECK(ex_editor_link_suggest_open(ed->editor));
            ex_editor_key(ed->editor, ex_ui_renderer(g_ui), EX_KEY_ENTER, 0);
            gl = ex_buffer_size(ex_doc_buffer(d));
            got = malloc(gl + 1);
            if (got) { gl = ex_buffer_read(ex_doc_buffer(d), 0, got, gl); got[gl] = 0; }
            CHECK(got && !strcmp(got, "see [text](Alpha.md)"));
            free(got);
        }
        ex_ui_release(g_ui, ed); ex_widget_remove(root, ed);
        ex_widget_free(ed);
        ex_doc_free(d);
    }
    {   /* Ctrl and click on a link reaches the application; a plain click only places the caret */
        const char *src = "see [[Nowhere]] here";
        ExDoc *d = ex_doc_create(src, strlen(src));
        ExWidget *ed = ex_widget_editor(g_ui, d, "Link editor");
        if (ed && ed->editor) {
            float x, y = 0, fx = -1;
            ed->width = ex_size_px(g_ui, 400); ed->height = ex_size_px(g_ui, 100);
            ex_widget_add(root, ed);
            ex_ui_layout(g_ui, root, 1000, 700);
            ex_ui_draw(g_ui, root, 1);
            ex_editor_set_mode(ed->editor, EX_EDITOR_SOURCE);
            ex_ui_layout(g_ui, root, 1000, 700);
            ex_ui_draw(g_ui, root, 1);
            ex_editor_set_link_click(ed->editor, on_link_click, NULL);
            y = ed->y + 14;
            for (x = ed->x; x < ed->x + 300; x += 2) { char t[100], h[50], b[50]; if (ex_editor_link_at(ed->editor, ex_ui_renderer(g_ui), x, y, t, sizeof t, h, sizeof h, b, sizeof b)) { fx = x; break; } }
            CHECK(fx > 0);
            if (fx > 0) {
                g_nclicks = 0;
                ex_editor_mouse(ed->editor, ex_ui_renderer(g_ui), EX_MOUSE_DOWN, fx, y, 0, 1);
                ex_editor_mouse(ed->editor, ex_ui_renderer(g_ui), EX_MOUSE_UP, fx, y, 0, 1);
                CHECK(g_nclicks == 0);
                ex_editor_mouse(ed->editor, ex_ui_renderer(g_ui), EX_MOUSE_DOWN, fx, y, EX_MOD_PRIMARY, 1);
                CHECK(g_nclicks == 1 && !strcmp(g_clicked, "Nowhere"));
            }
        }
        if (ed) { ex_ui_release(g_ui, ed); ex_widget_remove(root, ed); ex_widget_free(ed); }
        ex_doc_free(d);
    }
    /* the properties of the open note: add, edit, change the type of and remove one, as text edits of the front matter */
    snprintf(F.active, sizeof F.active, "Gamma.md");
    ex_panels_show(F.p, "fileprops");
    ex_ui_layout(g_ui, root, 1000, 700);
    list = find(root, EX_WIDGET_LIST, "Properties of this note");
    CHECK(list && wait_rows(list, 1, 3000) && has_row(list, "state"));
    {
        ExWidget *add = find(root, EX_WIDGET_BUTTON, "Add a property to this note"), *edit = find(root, EX_WIDGET_BUTTON, "Edit the selected property");
        ExWidget *rm = find(root, EX_WIDGET_BUTTON, "Remove the selected property from this note");
        char *tx;
        CHECK(add && edit && rm);
        if (add) add->on_click(add, add->on_click_user);
        CHECK(ex_panels_modal(F.p));
        type("priority");
        key(EX_KEY_ENTER, 0);
        CHECK(ex_panels_modal(F.p));                                            /* then the value */
        type("high");
        key(EX_KEY_ENTER, 0);
        tx = ex_platform_read_file(V "/Gamma.md", NULL);
        CHECK(tx && strstr(tx, "priority: high") && strstr(tx, "state: waiting") && strstr(tx, "Plain note about Beta"));
        free(tx);
        pump(800);
        CHECK(has_row(list, "priority"));
        {
            size_t i;
            for (i = 0; i < ex_list_count(list); i++) if (!strcmp(ex_list_row(list, i)->text, "priority")) ex_list_select(list, i);
            if (edit) edit->on_click(edit, edit->on_click_user);
            CHECK(ex_panels_modal(F.p));
            type("high now");                                                    /* the value is selected in the prompt */
            key(EX_KEY_ENTER, 0);
            tx = ex_platform_read_file(V "/Gamma.md", NULL);
            CHECK(tx && (strstr(tx, "priority: high now") || strstr(tx, "priority: \"high now\"")));
            free(tx);
            pump(800);
            for (i = 0; i < ex_list_count(list); i++) if (!strcmp(ex_list_row(list, i)->text, "priority")) ex_list_select(list, i);
            if (rm) rm->on_click(rm, rm->on_click_user);
            tx = ex_platform_read_file(V "/Gamma.md", NULL);
            CHECK(tx && !strstr(tx, "priority") && strstr(tx, "state: waiting"));
            free(tx);
        }
    }
    ex_panels_show(F.p, "files");
    /* the inline title renames the note: an invalid or taken name is refused with a message, a free one starts the rename */
    CHECK(ex_panels_rename_to(F.p, "Daily notes.md", "bad#name") == -1 && strstr(F.msg, "not a valid"));
    CHECK(ex_panels_rename_to(F.p, "Daily notes.md", "Alpha") == -1 && strstr(F.msg, "already exists"));
    CHECK(ex_panels_rename_to(F.p, "Daily notes.md", "") == -1);
    {
        int before = F.moved;
        CHECK(ex_panels_rename_to(F.p, "Daily notes.md", "  Daily renamed  ") == 0);
        pump(800);
        if (ex_panels_modal(F.p)) { ExWidget *no = find(ex_panels_overlay(F.p), EX_WIDGET_BUTTON, "Don't update"); if (no) no->on_click(no, no->on_click_user); pump(400); }
        CHECK(F.moved == before + 1 && !strcmp(F.moved_to, "Daily renamed.md"));
    }

    /* questions the application asks, and the earlier versions of a note (7e) */
    {
        ExWidget *ov, *list, *b;
        const char *hd = "panels_test_hist";
        const char *labels[3] = {"One", "Two", "Three"};
        ex_platform_remove_tree(hd);
        ex_panels_ask_text(F.p, "Save workspace layout", "Name of the layout", "", ask_text_cb, NULL);
        pump(50);
        type("started");
        key(EX_KEY_ENTER, 0);
        pump(50);
        CHECK(g_ask_text_n == 1 && !strcmp(g_ask_text, "started"));
        ex_panels_ask_text(F.p, "Save workspace layout", "Name of the layout", "x", ask_text_cb, NULL);
        pump(50);
        key(EX_KEY_ESCAPE, 0);
        pump(50);
        CHECK(g_ask_text_n == 1);                                                 /* Escape asks nothing of the application */
        {   /* ISSUES 73: the last line of a question can be changed while it is open (the PDF export's progress), only by its own title */
            ExWidget *lab;
            ex_panels_ask_confirm(F.p, "Export to PDF", "Exporting \"Note\".\nPreparing the text...", "Cancel", NULL, NULL, ask_confirm_cb, NULL);
            pump(50);
            CHECK(ex_panels_set_dialog_line(F.p, "Export to PDF", "Page 3, 40% done") == 0);
            CHECK(ex_panels_set_dialog_line(F.p, "Something else", "Nope") == -1);
            pump(50);
            ov = ex_panels_overlay(F.p);
            lab = ov ? label_text(ov, "Page 3, 40% done") : NULL;
            CHECK(lab != NULL && (!ov || !label_text(ov, "Preparing the text...")));
            ex_panels_close_dialog(F.p);
            CHECK(ex_panels_set_dialog_line(F.p, "Export to PDF", "Page 4") == -1);   /* no question open */
        }
        ex_panels_ask_confirm(F.p, "Manage", "The layout.", "Cancel", "Replace", "Delete", ask_confirm_cb, NULL);
        pump(50);
        ov = ex_panels_overlay(F.p);
        b = ov ? find(ov, EX_WIDGET_BUTTON, "Delete") : NULL;
        CHECK(b != NULL);
        if (b) b->on_click(b, b->on_click_user);
        pump(50);
        CHECK(g_ask_confirm == 3);
        ex_panels_ask_choice(F.p, "Load", labels, 3, ask_choice_cb, NULL);
        pump(50);
        key(EX_KEY_DOWN, 0); key(EX_KEY_ENTER, 0);
        pump(50);
        CHECK(g_ask_choice == 1);
        /* the same list with a row chosen when it opens (the ribbon chooser opens again on the row it changed) */
        g_ask_choice = -1;
        ex_panels_ask_choice_at(F.p, "Ribbon", labels, 3, 2, ask_choice_cb, NULL);
        pump(50);
        key(EX_KEY_ENTER, 0);
        pump(50);
        CHECK(g_ask_choice == 2);
        {   /* Insert template's list has a search field (ISSUES 69): words typed filter the rows, Enter picks the first match, the index is the label's */
            const char *tpls[5] = { "Daily", "Meetings/Weekly review", "Meetings/One to one", "Projects/Kickoff", "Weekly plan" };
            g_ask_choice = -1;
            ex_panels_ask_choice_search(F.p, "Insert template", tpls, 5, ask_choice_cb, NULL);
            pump(50);
            ov = ex_panels_overlay(F.p);
            list = ov ? find(ov, EX_WIDGET_LIST, "Insert template") : NULL;
            CHECK(list != NULL && ex_list_count(list) == 5);
            type("WEEK");
            pump(50);
            CHECK(list && ex_list_count(list) == 2 && has_row(list, "Weekly review") && has_row(list, "Weekly plan"));
            type(" pl");
            pump(50);
            CHECK(list && ex_list_count(list) == 1);
            key(EX_KEY_ENTER, 0);
            pump(50);
            CHECK(g_ask_choice == 4);                                              /* "Weekly plan" is the fifth label */
            g_ask_choice = -1;
            ex_panels_ask_choice_search(F.p, "Insert template", tpls, 5, ask_choice_cb, NULL);
            pump(50);
            type("meet");
            pump(50);
            key(EX_KEY_DOWN, 0); key(EX_KEY_ENTER, 0);
            pump(50);
            CHECK(g_ask_choice == 2);                                              /* the second of the two meetings */
            ex_panels_ask_choice_search(F.p, "Insert template", tpls, 5, ask_choice_cb, NULL);
            pump(50);
            type("nothing like it");
            pump(50);
            ov = ex_panels_overlay(F.p);
            list = ov ? find(ov, EX_WIDGET_LIST, "Insert template") : NULL;
            CHECK(list && ex_list_count(list) == 0);
            g_ask_choice = -1;
            key(EX_KEY_ENTER, 0);
            key(EX_KEY_ESCAPE, 0);
            pump(50);
            CHECK(g_ask_choice == -1 && ex_panels_overlay(F.p) == NULL);
        }

        /* the versions of Alpha.md: two snapshots and the other side of a conflict, listed newest first; choosing one gives its text and the changes */
        CHECK(ex_history_take(hd, "Alpha.md", "# Alpha\n\nOld text.\n", 19, 1700000000, EX_SNAP_AUTO) == 0);
        CHECK(ex_history_take(hd, "Alpha.md", "\xEF\xBB\xBF# Alpha\r\n\r\nNewer text.\r\n", 27, 1700000600, EX_SNAP_AUTO) == 0);
        CHECK(ex_history_take(hd, "Beta.md", "# Beta\n", 7, 1700000700, EX_SNAP_AUTO) == 0);
        snprintf(F.active, sizeof F.active, "Alpha.md");
        F.msg[0] = 0;
        ex_panels_history_open(F.p, hd, "Alpha.md");
        pump(400);
        ov = ex_panels_overlay(F.p);
        list = ov ? find(ov, EX_WIDGET_LIST, "Earlier versions of this note") : NULL;
        CHECK(list != NULL && ex_list_count(list) == 2);
        CHECK(list && has_row(list, "differ") && !has_row(list, "Beta"));
        g_hist_calls = 0;
        key(EX_KEY_ENTER, 0);                                                     /* the first row is the newer snapshot */
        pump(500);
        CHECK(g_hist_calls == 1 && !strcmp(g_hist_rel, "Alpha.md"));
        CHECK(g_hist_old && !strcmp(g_hist_old, "# Alpha\n\nNewer text.\n") && g_hist_len == strlen("# Alpha\n\nNewer text.\n"));   /* the editing form: no BOM, LF */
        if (!(strstr(g_hist_diff, "-Newer text.") && strstr(g_hist_diff, "that version") && strstr(g_hist_diff, "+See [[Beta"))) fprintf(stderr, "diff: [%s]\n", g_hist_diff);
        CHECK(strstr(g_hist_diff, "-Newer text.") && strstr(g_hist_diff, "that version") && strstr(g_hist_diff, "+See [[Beta"));
        /* ISSUES 50: a copy that another program wrote in Latin-1, with a NUL: listed with its changes and "not UTF-8", and chosen it gives
         * its text with each such byte as U+FFFD, so it can be restored */
        CHECK(ex_history_take(hd, "Alpha.md", "# Alpha\n\nCaf\xE9 \x00 end\n", 20, 1700001200, EX_SNAP_AUTO) == 0);
        ex_panels_history_open(F.p, hd, "Alpha.md");
        pump(400);
        ov = ex_panels_overlay(F.p);
        list = ov ? find(ov, EX_WIDGET_LIST, "Earlier versions of this note") : NULL;
        CHECK(list != NULL && ex_list_count(list) == 3);
        CHECK(list && has_row(list, "not UTF-8") && has_row(list, "differ"));
        g_hist_calls = 0;
        key(EX_KEY_ENTER, 0);                                                     /* the newest: the conflict's copy */
        pump(500);
        CHECK(g_hist_calls == 1 && strstr(g_hist_label, "not UTF-8") != NULL);
        CHECK(g_hist_old && !strcmp(g_hist_old, "# Alpha\n\nCaf\xEF\xBF\xBD \xEF\xBF\xBD end\n") && g_hist_len == strlen(g_hist_old));
        {   /* the repair itself */
            size_t rl = 0, bad = 0;
            char *r = ex_utf8_repair("a\xC3\xA9\xC3\x28\xF0\x9F\x98", 8, &rl, &bad);
            CHECK(r && !strcmp(r, "a\xC3\xA9\xEF\xBF\xBD(\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD") && rl == strlen(r) && bad == 4);   /* a bad lead, then a cut-off emoji: one for each byte */
            free(r);
            r = ex_utf8_repair("", 0, &rl, &bad);
            CHECK(r && rl == 0 && bad == 0);
            free(r);
        }
        /* a note with no earlier version says so */
        g_hist_calls = 0;
        snprintf(F.active, sizeof F.active, "Gamma.md");
        ex_panels_history_open(F.p, hd, "Gamma.md");
        pump(300);
        CHECK(g_hist_calls == 0 && strstr(F.msg, "no earlier versions") != NULL);
        /* clearing */
        ex_panels_history_clear(F.p, hd);
        pump(300);
        CHECK(strstr(F.msg, "snapshots deleted") != NULL);
        {   ExSnapshot *l = NULL; size_t n = ex_history_list(hd, "Alpha.md", &l); CHECK(n == 0); ex_history_free(l, n); }
        ex_platform_remove_tree(hd);
        free(g_hist_old);
    }

    if (getenv("PANELS_SHOT")) {
        char path[600];
        ex_panels_search_for(F.p, "beta");
        snprintf(F.active, sizeof F.active, "Alpha.md");
        ex_panels_show(F.p, "backlinks");
        ex_panels_show(F.p, "search");
        pump(900);
        {   ExWidget *b = find(root, EX_WIDGET_BUTTON, "Show unlinked mentions"); if (b) b->on_click(b, b->on_click_user); }
        pump(900);
        snprintf(path, sizeof path, "%s_panels.ppm", getenv("PANELS_SHOT"));
        shot(r, root, path);
        ex_panels_open_switcher(F.p);
        type("al");
        pump(100);
        snprintf(path, sizeof path, "%s_switcher.ppm", getenv("PANELS_SHOT"));
        shot(r, root, path);
        ex_panels_close_dialog(F.p);
        ex_panels_open_palette(F.p);
        type("outline");
        pump(100);
        snprintf(path, sizeof path, "%s_palette.ppm", getenv("PANELS_SHOT"));
        shot(r, root, path);
    }
    ex_panels_free(F.p);
    ex_widget_free(files);
    ex_widget_free(root);
    ex_commands_free(commands); ex_features_free(features); ex_settings_close(settings); ex_ws_free(ws); ex_vault_close(F.vault);
    ex_ui_free(g_ui); ex_theme_free(&theme); ex_renderer_destroy(r);
    free(F.replaced);
    drop_active_heap();
    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("ok\n");
    return 0;
}
