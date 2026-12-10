#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_extract.h"
#include "exhaust_fuzzy.h"
#include "exhaust_platform.h"
#include "exhaust_propsuggest.h"
#include "exhaust_vault.h"
#include "exhaust_graphview.h"
#include "panels_internal.h"

unsigned long now_ms(void) { return (unsigned long)ex_platform_now_ms(); }
char *dup_s(const char *s) { size_t n; char *p; if (!s) return NULL; n = strlen(s); p = malloc(n + 1); if (p) memcpy(p, s, n + 1); return p; }

char *field_text_of(ExDoc *d) {
    char *t = ex_buffer_text(ex_doc_buffer(d), NULL), *nl;
    if (!t) return NULL;
    nl = strpbrk(t, "\r\n");
    if (nl) *nl = 0;
    return t;
}

void set_doc_text(ExDoc *d, const char *text) {
    ExChange c;
    ExSel all;
    c.offset = 0; c.remove_len = ex_buffer_size(ex_doc_buffer(d)); c.text = text; c.text_len = strlen(text);
    ex_doc_apply(d, &c, 1, 0, NULL, 0);
    ex_doc_seal(d);
    all.anchor = 0; all.head = strlen(text);
    ex_doc_set_selections(d, &all, 1);
}

ExWidget *make_field(ExPanels *p, ExDoc *doc, const char *name, int (*key)(ExWidget *, ExKey, int, void *), void *user) {
    ExWidget *f = ex_widget_editor(p->ui, doc, name);
    if (!f) return NULL;
    f->bg_token = EX_COLOR_BACKGROUND; f->border_token = EX_COLOR_BORDER; f->radius_token = EX_SIZE_RADIUS;
    f->height = ex_size_token(EX_SIZE_TAB_HEIGHT, 1.0f); f->width = ex_size_grow();
    f->on_key = key; f->on_key_user = user;
    return f;
}

ExWidget *make_button(ExPanels *p, const char *text, const char *name, ExClickFn fn) {
    ExWidget *b = ex_widget_button(p->ui, text, fn, p);
    if (b && name) { free(b->name); b->name = dup_s(name); }
    return b;
}

void note_title(const char *path, char *out, size_t cap) {
    const char *b = strrchr(path, '/');
    size_t n;
    b = b ? b + 1 : path;
    n = strlen(b);
    if (n > 3 && !strcmp(b + n - 3, ".md")) n -= 3;
    if (n >= cap) n = cap - 1;
    memcpy(out, b, n); out[n] = 0;
}

void send_job(ExPanels *p, QJob *j) { if (p->svc) qservice_post(p->svc, j); else { qres_free(NULL); free(j); } }

void panels_open_note(ExPanels *p, const char *path, size_t offset, int new_tab) {
    if (p->in.host.open_note) p->in.host.open_note(p->in.host.user, path, offset, new_tab);
}

/* ---- creation ---- */

static size_t split_list(const char *value, char **block, const char ***items) {
    char *copy = dup_s(value ? value : ""), *tok, *save;
    const char **list = NULL;
    size_t n = 0;
    for (tok = copy; tok; tok = save) {
        const char **nl;
        save = strchr(tok, ',');
        if (save) *save++ = 0;
        while (*tok == ' ') tok++;
        if (!*tok) continue;
        nl = realloc(list, (n + 1) * sizeof *nl);
        if (!nl) break;
        list = nl; list[n++] = tok;
    }
    *block = copy; *items = list;
    return n;
}

static void on_feature(const char *id, int enabled, void *user) { (void)id; (void)enabled; views_features(user); }

ExPanels *ex_panels_create(const ExPanelsInit *init) {
    ExPanels *p = calloc(1, sizeof *p);
    char *block = NULL;
    const char **excl = NULL;
    size_t nex;
    if (!p) return NULL;
    p->in = *init;
    ex_graphopts_defaults(&p->graph_opts);
    p->ui = init->ui;
    p->root = dup_s(init->vault_root);
    p->index_path = init->index_path ? dup_s(init->index_path) : ex_index_path_for_vault(init->vault_id);
    p->results = ex_queue_create(init->wake, init->wake_user);
    p->active[0] = V_FILES; p->active[1] = V_BACKLINKS;
    if (!p->root || !p->index_path || !p->results) { ex_panels_free(p); return NULL; }
    nex = split_list(ex_settings_get(init->settings, "files", "excluded"), &block, &excl);
    p->indexer = ex_indexer_start(p->index_path, p->root, excl, nex, 3, p->results);
    free(block); free(excl);
    p->svc = qservice_start(p->index_path, p->root, p->results, 5);
    p->bookmarks = ex_bookmarks_load(p->root, 1);
    p->saved = ex_saved_queries_load(p->root);
    views_build(p);
    fileactions_init(p);
    {   /* the panel shown on each side when the vault was closed */
        int side, i;
        for (side = 0; side < 2; side++) {
            size_t k, n = ex_ws_panel_count(p->in.ws, side ? EX_SIDE_RIGHT : EX_SIDE_LEFT);
            for (k = 0; k < n; k++) for (i = 0; i < V_COUNT; i++) if (p->views[i].side == side && !strcmp(p->views[i].id, ex_ws_panel(p->in.ws, side ? EX_SIDE_RIGHT : EX_SIDE_LEFT, k))) p->active[side] = i;
        }
    }
    if (ex_ws_search_text(p->in.ws)[0]) views_set_search_text(p, ex_ws_search_text(p->in.ws));
    views_features(p);
    if (p->indexer) ex_indexer_sync(p->indexer);
    {
        QJob *j = qjob_new(QJ_SNAPSHOT, ++p->next_req);
        if (j) { j->include_attachments = ex_settings_get_bool(p->in.settings, "quick_switcher", "show_attachments"); send_job(p, j); }
    }
    return p;
}

void ex_panels_free(ExPanels *p) {
    size_t i;
    if (!p) return;
    dialogs_free(p);
    history_free(p);
    ex_indexer_stop(p->indexer);
    qservice_stop(p->svc);
    ex_index_close(p->reader);
    ex_bookmarks_free(p->bookmarks);
    ex_saved_queries_free(p->saved);
    ex_switcher_free(p->snapshot);
    ex_propsuggest_free(p->psug);
    {   /* the widgets: the explorer belongs to the application, so it is taken out first */
        View *f = &p->views[V_FILES];
        if (f->root && f->root->parent) { ex_ui_release(p->ui, f->root); ex_widget_remove(f->root->parent, f->root); }
    }
    if (p->bottom) { ex_ui_release(p->ui, p->bottom); if (p->bottom->parent) ex_widget_remove(p->bottom->parent, p->bottom); ex_widget_free(p->bottom); }
    if (p->left) { ex_ui_release(p->ui, p->left); if (p->left->parent) ex_widget_remove(p->left->parent, p->left); ex_widget_free(p->left); }
    if (p->right) { ex_ui_release(p->ui, p->right); if (p->right->parent) ex_widget_remove(p->right->parent, p->right); ex_widget_free(p->right); }
    views_free(p);
    {
        ExMessage m;
        if (p->results) while (ex_queue_pop(p->results, &m)) if (m.payload && m.free_payload) m.free_payload(m.payload);
    }
    ex_queue_destroy(p->results);
    for (i = 0; i < p->nrecent; i++) free(p->recent[i]);
    delete_state_free(p);
    free(p->cur_path); free(p->local_center); free(p->root); free(p->index_path); free(p->dialog_arg_text);
    for (i = 0; i < p->npending; i++) { free((char *)p->pending_moves[i].from); free((char *)p->pending_moves[i].to); }
    free(p->pending_moves);
    free(p);
}

ExWidget *ex_panels_left(ExPanels *p) { return p->left; }
ExWidget *ex_panels_right(ExPanels *p) { return p->right; }
ExWidget *ex_panels_bottom(ExPanels *p) { return p->bottom; }
ExWidget *ex_panels_overlay(ExPanels *p) { return p->overlay ? p->overlay : p->preview; }
int ex_panels_modal(const ExPanels *p) { return p->overlay != NULL; }
int ex_panels_index_ready(const ExPanels *p) { return p->index_ready; }
unsigned long ex_panels_index_generation(const ExPanels *p) { return p->index_gen; }

static void graph_msg_ok(ExPanels *p, int button, void *arg) { (void)p; (void)button; (void)arg; }

void ex_panels_set_side_tabs(ExPanels *p, int available, int showing) {
    if (p->b_side) { p->b_side->hidden = !available; p->b_side->selected = available && showing; }
    if (p->right_stack) p->right_stack->hidden = available && showing;
}

int ex_panels_take_right_click(ExPanels *p, int *to_tabs) {
    if (p->side_clicked) { p->side_clicked = 0; p->right_clicked = 0; *to_tabs = 1; return 1; }
    if (p->right_clicked) { p->right_clicked = 0; *to_tabs = 0; return 1; }
    return 0;
}

void ex_panels_graph_options(ExPanels *p, const ExGraphOptions *o) {
    if (!p || !o) return;
    p->graph_opts = *o;
    p->graph_stale = 1; p->local_stale = 1;
    p->local_sent_at = now_ms() > 1350 ? now_ms() - 1350 : 1;
    p->graph_sent_at = now_ms() > 1350 ? now_ms() - 1350 : 1;               /* a changed filter reads the graph again in 150 ms (a query typed letter by letter is read once) */
}

void ex_panels_local_graph(ExPanels *p, int wanted, const char *center) {
    int same = (center == NULL) == (p->local_center == NULL) && (!center || !strcmp(center, p->local_center));
    if (wanted && !p->local_wanted) { p->local_stale = 1; p->local_sent_at = 0; }
    p->local_wanted = wanted != 0;
    if (!same) { free(p->local_center); p->local_center = center ? dup_s(center) : NULL; p->local_stale = 1; p->local_sent_at = 0; }
}

void ex_panels_graph_wanted(ExPanels *p, int wanted) {
    if (wanted && !p->graph_wanted) { p->graph_stale = 1; p->graph_sent_at = 0; }          /* opening the graph reads it at once */
    p->graph_wanted = wanted != 0;
}

void ex_panels_show(ExPanels *p, const char *panel) { View *v = view_by_id(p, panel); if (v) views_show(p, (int)(v - p->views)); }
void ex_panels_expand_queries(ExPanels *p, const char *path, const char *text, size_t len) {
    QJob *j;
    int queries = ex_features_enabled(p->in.features, "search") && (strstr(text, "```query") || strstr(text, "~~~query"));
    int bases = ex_features_enabled(p->in.features, "bases") && (strstr(text, "```base") || strstr(text, "~~~base") || strstr(text, ".base]]") || strstr(text, ".base#") || strstr(text, ".base|"));
    int embeds = strstr(text, "![[") != NULL;                                       /* the notes a note embeds (6c-v) */
    if (!p->index_ready || !(queries || bases || embeds)) return;
    j = qjob_new(QJ_EXPAND, ++p->next_req);
    if (!j) return;
    j->a = dup_s(path);
    j->text = malloc(len + 1);
    if (j->text) { memcpy(j->text, text, len); j->text[len] = 0; j->len = len; }
    send_job(p, j);
}

void ex_panels_expand_for_export(ExPanels *p, const char *path, const char *text, size_t len) {
    QJob *j;
    if (!p || !path || !text) return;
    if (!p->index_ready) { if (p->in.host.export_text) p->in.host.export_text(p->in.host.user, path, NULL); return; }
    j = qjob_new(QJ_EXPAND, ++p->next_req);
    if (!j) { if (p->in.host.export_text) p->in.host.export_text(p->in.host.user, path, NULL); return; }
    j->a = dup_s(path); j->i1 = 1;
    j->text = malloc(len + 1);
    if (j->text) { memcpy(j->text, text, len); j->text[len] = 0; j->len = len; }
    send_job(p, j);
}

void ex_panels_open_switcher(ExPanels *p) { if (ex_features_enabled(p->in.features, "quick_switcher")) dialog_switcher(p); }
void ex_panels_open_palette(ExPanels *p) { if (ex_features_enabled(p->in.features, "command_palette")) dialog_palette(p); }
void ex_panels_close_dialog(ExPanels *p) { if (p->dkind == D_INLINE) { dialog_commit(p); return; } dialog_close(p); }

/* ---- following the application ---- */

void ex_panels_note_opened(ExPanels *p, const char *path) {
    size_t i;
    for (i = 0; i < p->nrecent; i++) if (!strcmp(p->recent[i], path)) { char *t = p->recent[i]; memmove(&p->recent[1], &p->recent[0], i * sizeof *p->recent); p->recent[0] = t; return; }
    if (p->nrecent == 16) free(p->recent[--p->nrecent]);
    memmove(&p->recent[1], &p->recent[0], p->nrecent * sizeof *p->recent);
    p->recent[0] = dup_s(path);
    p->nrecent++;
}

/* While the links of a rename are being written, the index must stay as it was before the move (the rewrite asks it where each link pointed): a change the
 * watcher reports then (the move itself, a save) waits, and one full sync follows the rewrite (finish_rename). */
void ex_panels_file_changed(ExPanels *p, const char *path) { if (p->rename_busy) { p->sync_after_rename = 1; return; } if (p->indexer) ex_indexer_file_changed(p->indexer, path); p->index_dirty_at = now_ms(); }
void ex_panels_file_removed(ExPanels *p, const char *path) { if (p->rename_busy) { p->sync_after_rename = 1; return; } if (p->indexer) ex_indexer_file_removed(p->indexer, path); p->index_dirty_at = now_ms(); }
void ex_panels_tree_changed(ExPanels *p) { if (p->rename_busy) { p->sync_after_rename = 1; return; } if (p->indexer) ex_indexer_sync(p->indexer); p->index_dirty_at = now_ms(); }
void ex_panels_files_moved(ExPanels *p, const char *from, const char *to) { if (p->bookmarks && ex_bookmarks_follow_rename(p->bookmarks, from, to)) p->views[V_BOOKMARKS].stale = 1; }

static void mark_index_views_stale(ExPanels *p) {
    p->index_gen++;
    p->views[V_BACKLINKS].stale = p->views[V_OUTGOING].stale = p->views[V_TAGS].stale = p->views[V_PROPS].stale = 1;
    if (p->views[V_SEARCH].rows.n || ex_ws_search_text(p->in.ws)[0]) p->views[V_SEARCH].stale = 1;
}

/* ---- renaming ---- */

static void finish_rename(ExPanels *p, QRes *r) {
    size_t i;
    char msg[200];
    p->rename_busy = 0;
    for (i = 0; i < p->npending; i++) { ex_panels_file_removed(p, p->pending_moves[i].from); ex_panels_file_changed(p, p->pending_moves[i].to); }
    if (p->rename_is_dir) ex_panels_tree_changed(p);
    if (r) for (i = 0; i < r->report.n; i++) ex_panels_file_changed(p, r->report.paths[i]);
    for (i = 0; i < p->npending; i++) { free((char *)p->pending_moves[i].from); free((char *)p->pending_moves[i].to); }
    free(p->pending_moves); p->pending_moves = NULL; p->npending = 0;
    snprintf(msg, sizeof msg, r && r->total ? "Renamed. %zu link%s in %zu note%s updated." : "Renamed.", r ? r->total : 0, r && r->total == 1 ? "" : "s", r ? r->changed : 0, r && r->changed == 1 ? "" : "s");
    if (r && !r->ok) snprintf(msg, sizeof msg, "Renamed, but some notes could not be read or written: %zu link%s in %zu note%s updated.", r->total, r->total == 1 ? "" : "s", r->changed, r->changed == 1 ? "" : "s");
    if (p->in.host.message) p->in.host.message(p->in.host.user, msg);
    if (p->sync_after_rename) { p->sync_after_rename = 0; ex_panels_tree_changed(p); }   /* what the watcher reported meanwhile */
    mark_index_views_stale(p);
}

static void proceed_rename(ExPanels *p, int update) {
    int rc;
    size_t i;
    if (p->in.host.flush_notes) p->in.host.flush_notes(p->in.host.user);
    p->rename_busy = update && p->index_ready && p->npending;              /* from before the move: the indexer must not learn of it before the links are written */
    rc = p->in.host.move_file ? p->in.host.move_file(p->in.host.user, p->rename_from, p->rename_to) : -1;
    if (rc != 0) {
        p->rename_busy = 0;
        if (p->sync_after_rename) { p->sync_after_rename = 0; ex_panels_tree_changed(p); }
        for (i = 0; i < p->npending; i++) { free((char *)p->pending_moves[i].from); free((char *)p->pending_moves[i].to); }
        free(p->pending_moves); p->pending_moves = NULL; p->npending = 0;
        if (p->in.host.message) p->in.host.message(p->in.host.user, "The file could not be renamed: the name is taken or the disk refused.");
        return;
    }
    for (i = 0; i < p->npending; i++) ex_panels_files_moved(p, p->pending_moves[i].from, p->pending_moves[i].to);
    if (p->rename_is_dir) ex_panels_files_moved(p, p->rename_from, p->rename_to);
    if (update && p->index_ready && p->npending) {
        QJob *j = qjob_new(QJ_REWRITE, p->req_rewrite = ++p->next_req);
        if (j) {
            j->moves = calloc(p->npending, sizeof *j->moves);
            if (j->moves) {
                for (i = 0; i < p->npending; i++) { j->moves[i].from = dup_s(p->pending_moves[i].from); j->moves[i].to = dup_s(p->pending_moves[i].to); }
                j->nmoves = p->npending;
                send_job(p, j);
                return;
            }
            free(j);
        }
    }
    finish_rename(p, NULL);
}

/* A move made already by someone else (a plugin's vault.rename, ISSUES 77): the links to the moved notes are rewritten on the service thread as after Exhaust's own
 * rename. moves are the notes that moved (copied); is_dir says a folder moved. -1 while another rename is still being finished (its links are not touched then). */
static void wait_rename(ExPanels *p, const char *from, const char *to, const ExMove *moves, size_t n, int is_dir, int moved);
int ex_panels_follow_moves(ExPanels *p, const ExMove *moves, size_t n, int is_dir) {
    size_t i;
    if (!p) return -1;
    if (p->npending || !p->index_ready) { wait_rename(p, NULL, NULL, moves, n, is_dir, 1); return 0; }   /* after the rename in flight, or once the index is ready */
    p->pending_moves = n ? calloc(n, sizeof *p->pending_moves) : NULL;
    if (n && !p->pending_moves) return -1;
    for (i = 0; i < n; i++) { p->pending_moves[i].from = dup_s(moves[i].from); p->pending_moves[i].to = dup_s(moves[i].to); }
    p->npending = n;
    p->rename_is_dir = is_dir;
    for (i = 0; i < n; i++) ex_panels_files_moved(p, moves[i].from, moves[i].to);
    if (p->index_ready && n) {
        QJob *j = qjob_new(QJ_REWRITE, p->req_rewrite = ++p->next_req);
        p->rename_busy = 1;
        if (j) {
            j->moves = calloc(n, sizeof *j->moves);
            if (j->moves) {
                for (i = 0; i < n; i++) { j->moves[i].from = dup_s(moves[i].from); j->moves[i].to = dup_s(moves[i].to); }
                j->nmoves = n;
                send_job(p, j);
                return 0;
            }
            free(j);
        }
    }
    finish_rename(p, NULL);
    return 0;
}

static void confirm_done(ExPanels *p, int button, void *arg) {
    (void)arg;
    if (button == 1) proceed_rename(p, 1);
    else if (button == 2) proceed_rename(p, 0);
    else { size_t i; for (i = 0; i < p->npending; i++) { free((char *)p->pending_moves[i].from); free((char *)p->pending_moves[i].to); } free(p->pending_moves); p->pending_moves = NULL; p->npending = 0; }
}

/* The switch auto_update_links (on by default) says whether links follow a renamed note at all; link_update (default automatic since 2026-12-10) whether
 * they are updated at once or after a question. Off is off, whatever link_update says. */
void link_update_mode(ExPanels *p) {
    const char *m = ex_settings_get(p->in.settings, "files", "link_update");
    if (!ex_settings_get_bool(p->in.settings, "files", "auto_update_links")) { p->link_mode = 2; return; }
    p->link_mode = m && !strcmp(m, "ask") ? 0 : m && !strcmp(m, "off") ? 2 : 1;
}

/* The files that move: the note, or everything under a folder (from the index). */
static void collect_moves(ExPanels *p, const char *from, const char *to, int is_dir) {
    size_t i;
    for (i = 0; i < p->npending; i++) { free((char *)p->pending_moves[i].from); free((char *)p->pending_moves[i].to); }
    free(p->pending_moves); p->pending_moves = NULL; p->npending = 0;
    if (!is_dir) {
        p->pending_moves = calloc(1, sizeof *p->pending_moves);
        if (p->pending_moves) { p->pending_moves[0].from = dup_s(from); p->pending_moves[0].to = dup_s(to); p->npending = 1; }
        return;
    }
    if (!p->reader && p->index_ready) p->reader = ex_index_open(p->index_path, 0, NULL, 0);
    if (p->reader) {
        char **paths = NULL;
        size_t n = 0, fl = strlen(from);
        if (ex_index_files_under(p->reader, from, &paths, &n) == 0) {
            p->pending_moves = calloc(n ? n : 1, sizeof *p->pending_moves);
            for (i = 0; p->pending_moves && i < n; i++) {
                char *np = malloc(strlen(to) + strlen(paths[i]) - fl + 1);
                if (!np) continue;
                strcpy(np, to); strcat(np, paths[i] + fl);
                p->pending_moves[p->npending].from = dup_s(paths[i]); p->pending_moves[p->npending].to = np; p->npending++;
            }
            ex_paths_free(paths, n);
        }
    }
}

/* A rename that cannot start now: another one is still being finished (its moves and links), or the links must be updated and the index is not ready yet (it
 * would find none of them). It starts in order once that is over (ex_panels_update). moved: the files moved already (a plugin's rename), only the links wait. */
static void wait_rename(ExPanels *p, const char *from, const char *to, const ExMove *moves, size_t n, int is_dir, int moved) {
    struct RenameWait *w;
    size_t i;
    if (p->nwaits == sizeof p->waits / sizeof p->waits[0]) { if (p->in.host.message) p->in.host.message(p->in.host.user, "Too many renames are waiting for the index: try again in a moment."); return; }
    w = &p->waits[p->nwaits];
    memset(w, 0, sizeof *w);
    if (from) snprintf(w->from, sizeof w->from, "%s", from);
    if (to) snprintf(w->to, sizeof w->to, "%s", to);
    w->moved = moved; w->is_dir = is_dir;
    if (n) {
        w->moves = calloc(n, sizeof *w->moves);
        if (!w->moves) return;
        for (i = 0; i < n; i++) { w->moves[i].from = dup_s(moves[i].from); w->moves[i].to = dup_s(moves[i].to); }
        w->n = n;
    }
    p->nwaits++;
    if (!p->index_ready && p->in.host.message) p->in.host.message(p->in.host.user, moved ? "The links to the renamed file are updated as soon as the index is ready." : "The index is still being built: the rename happens as soon as it is ready, so the links to it are updated too.");
}
static void run_waiting_rename(ExPanels *p) {
    struct RenameWait w = p->waits[0];
    size_t i;
    memmove(&p->waits[0], &p->waits[1], (p->nwaits - 1) * sizeof p->waits[0]);
    p->nwaits--;
    p->from_queue = 1;
    if (w.moved) ex_panels_follow_moves(p, w.moves, w.n, w.is_dir);
    else do_rename_flow(p, w.from, w.to);
    p->from_queue = 0;
    for (i = 0; i < w.n; i++) { free((char *)w.moves[i].from); free((char *)w.moves[i].to); }
    free(w.moves);
}

void do_rename_flow(ExPanels *p, const char *from, const char *to) {
    ExPathInfo info;
    char abs[1100];
    link_update_mode(p);
    if (p->npending || (p->nwaits && !p->from_queue) || (p->link_mode != 2 && !p->index_ready)) { wait_rename(p, from, to, NULL, 0, 0, 0); return; }
    snprintf(abs, sizeof abs, "%s/%s", p->root, from);
    p->rename_is_dir = ex_platform_path_info(abs, &info) == 0 && info.is_dir;
    snprintf(p->rename_from, sizeof p->rename_from, "%s", from);
    snprintf(p->rename_to, sizeof p->rename_to, "%s", to);
    link_update_mode(p);
    collect_moves(p, from, to, p->rename_is_dir);
    if (p->link_mode == 2) { proceed_rename(p, 0); return; }
    if (p->link_mode == 1) { proceed_rename(p, 1); return; }
    {   /* ask: first count what would change */
        QJob *j = qjob_new(QJ_PLAN, p->req_plan = ++p->next_req);
        size_t i;
        if (!j) { proceed_rename(p, 0); return; }
        j->moves = calloc(p->npending ? p->npending : 1, sizeof *j->moves);
        for (i = 0; j->moves && i < p->npending; i++) { j->moves[i].from = dup_s(p->pending_moves[i].from); j->moves[i].to = dup_s(p->pending_moves[i].to); }
        j->nmoves = p->npending;
        send_job(p, j);
        if (p->in.host.message) p->in.host.message(p->in.host.user, "Looking for links to update...");
    }
}

static void rename_prompt_done(ExPanels *p, const char *text, void *arg) {
    const char *from = arg;
    char to[512], seg[512], *s, *slash;
    size_t n = strlen(from);
    int note = n > 3 && !strcmp(from + n - 3, ".md");
    ExPathInfo info;
    char abs[1100];
    snprintf(to, sizeof to, "%s", text);
    while (to[0] == '/') memmove(to, to + 1, strlen(to));
    n = strlen(to);
    while (n && to[n - 1] == '/') to[--n] = 0;
    if (note && !(n > 3 && !strcmp(to + n - 3, ".md"))) strncat(to, ".md", sizeof to - strlen(to) - 1);
    snprintf(seg, sizeof seg, "%s", to);
    for (s = seg; s && *s; s = slash ? slash + 1 : NULL) {
        slash = strchr(s, '/');
        if (slash) *slash = 0;
        if (!ex_name_valid(s)) { if (p->in.host.message) p->in.host.message(p->in.host.user, "That is not a valid name: it cannot contain # ^ [ ] | : or %% pairs."); return; }
    }
    if (!to[0] || !strcmp(to, from)) return;
    snprintf(abs, sizeof abs, "%s/%s", p->root, to);
    if (ex_platform_path_info(abs, &info) == 0) { if (p->in.host.message) p->in.host.message(p->in.host.user, "Something with that name already exists."); return; }
    do_rename_flow(p, from, to);
}

void ex_panels_rename_file(ExPanels *p, const char *path) {
    char initial[512];
    size_t n = strlen(path);
    free(p->dialog_arg_text);
    p->dialog_arg_text = dup_s(path);
    snprintf(initial, sizeof initial, "%s", path);
    if (n > 3 && !strcmp(path + n - 3, ".md")) initial[n - 3] = 0;
    dialog_prompt(p, "Rename or move", "New name or path from the vault", initial, rename_prompt_done, p->dialog_arg_text);
}

int ex_panels_rename_to(ExPanels *p, const char *path, const char *new_name) {
    char to[700], abs[1400], name[300];
    const char *slash = strrchr(path, '/'), *base = slash ? slash + 1 : path, *dot = strrchr(base, '.');
    ExPathInfo info;
    size_t n;
    snprintf(abs, sizeof abs, "%s/%s", p->root, path);
    if (ex_platform_path_info(abs, &info) == 0 && info.is_dir) dot = NULL;           /* a folder has no extension to keep */
    else if (!dot) dot = ".md";
    snprintf(name, sizeof name, "%s", new_name);
    for (n = strlen(name); n > 0 && (name[n - 1] == ' ' || name[n - 1] == '\t'); n--) name[n - 1] = 0;
    for (n = 0; name[n] == ' ' || name[n] == '\t'; n++) {}
    memmove(name, name + n, strlen(name + n) + 1);
    if (!name[0] || !ex_name_valid(name)) {
        if (p->in.host.message) p->in.host.message(p->in.host.user, "That is not a valid note name (no  # ^ [ ] | : and not empty).");
        return -1;
    }
    snprintf(to, sizeof to, "%.*s%s%s%s", slash ? (int)(slash - path) : 0, path, slash ? "/" : "", name, dot ? dot : "");
    if (!strcmp(to, path)) return 0;
    snprintf(abs, sizeof abs, "%s/%s", p->root, to);
    if (ex_platform_path_info(abs, &info) == 0) {
        if (p->in.host.message) p->in.host.message(p->in.host.user, "A note with that name already exists.");
        return -1;
    }
    do_rename_flow(p, path, to);
    return 0;
}

static void handle_plan(ExPanels *p, QRes *r) {
    char msg[400], from[300];
    if (r->req != p->req_plan) return;
    if (!r->ok || r->total == 0) { proceed_rename(p, r->ok ? 1 : 0); return; }
    note_title(p->rename_from, from, sizeof from);
    snprintf(msg, sizeof msg, "%zu link%s in %zu note%s point%s to \"%s\".\nUpdate %s so nothing breaks?", r->total, r->total == 1 ? "" : "s", r->changed, r->changed == 1 ? "" : "s", r->total == 1 ? "s" : "", from, r->total == 1 ? "it" : "them");
    dialog_confirm(p, "Update links?", msg, "Update links", "Don't update", "Cancel", confirm_done, NULL);
}

/* ---- merging notes (6e-ii) ---- */

void ex_panels_merge_notes(ExPanels *p, const char *from, const char *into, const char *tpl, size_t tpl_len) {
    QJob *j;
    const char *df, *tf;
    if (!p || !from || !into || !strcmp(from, into)) return;
    if (!p->index_ready) { if (p->in.host.message) p->in.host.message(p->in.host.user, "The index is not ready yet: try again in a moment."); return; }
    if (p->in.host.flush_notes) p->in.host.flush_notes(p->in.host.user);
    j = qjob_new(QJ_MERGE, p->req_merge = ++p->next_req);
    if (!j) return;
    df = ex_settings_get(p->in.settings, "templates", "date_format");
    tf = ex_settings_get(p->in.settings, "templates", "time_format");
    j->a = dup_s(from); j->b = dup_s(into);
    j->fmt1 = dup_s(df ? df : ""); j->fmt2 = dup_s(tf ? tf : "");
    if (tpl && tpl_len) { j->text = malloc(tpl_len + 1); if (j->text) { memcpy(j->text, tpl, tpl_len); j->text[tpl_len] = 0; j->len = tpl_len; } }
    snprintf(p->merge_from, sizeof p->merge_from, "%s", from);
    snprintf(p->merge_into, sizeof p->merge_into, "%s", into);
    send_job(p, j);
    if (p->in.host.message) p->in.host.message(p->in.host.user, "Merging...");
}

void ex_panels_convert_frontmatter(ExPanels *p) {
    QJob *j;
    if (!p) return;
    if (!p->index_ready) { if (p->in.host.message) p->in.host.message(p->in.host.user, "The index is not ready yet: try again in a moment."); return; }
    if (p->in.host.flush_notes) p->in.host.flush_notes(p->in.host.user);
    j = qjob_new(QJ_PROPOP, p->req_propop = ++p->next_req);
    if (!j) return;
    j->i1 = 2;
    send_job(p, j);
    if (p->in.host.message) p->in.host.message(p->in.host.user, "Converting...");
}

static void finish_merge(ExPanels *p, QRes *r) {
    char msg[700];
    size_t i;
    if (!r->ok) { if (p->in.host.message) p->in.host.message(p->in.host.user, r->summary[0] ? r->summary : "The notes could not be merged."); return; }
    for (i = 0; i < r->report.n; i++) ex_panels_file_changed(p, r->report.paths[i]);
    ex_panels_file_changed(p, p->merge_into);
    if (p->in.host.file_op) p->in.host.file_op(p->in.host.user, EX_FILEOP_DELETE, p->merge_from, NULL);       /* by files.trash_mode; its tabs close */
    ex_panels_file_removed(p, p->merge_from);
    if (p->in.host.open_note) p->in.host.open_note(p->in.host.user, p->merge_into, (size_t)-1, 0);
    snprintf(msg, sizeof msg, "Merged \"%.100s\" into \"%.100s\". %s.", p->merge_from, p->merge_into, r->summary);
    if (p->in.host.message) p->in.host.message(p->in.host.user, msg);
    mark_index_views_stale(p);
}

/* ---- the frame loop ---- */

void ex_panels_update(ExPanels *p) {
    ExMessage m;
    unsigned long now = now_ms();
    const char *path;
    unsigned long ver;
    while (ex_queue_pop(p->results, &m)) {
        if (m.type == EX_MSG_SERVICE && m.payload) {
            QRes *r = m.payload;
            switch (r->kind) {
            case QJ_PLAN: handle_plan(p, r); break;
            case QJ_REWRITE: if (r->req == p->req_rewrite) finish_rename(p, r); break;
            case QJ_MERGE: if (r->req == p->req_merge) finish_merge(p, r); break;
            case QJ_PREVIEW: preview_result(p, r); break;
            case QJ_GRAPH:
                if (r->req == p->local_req && r->ok && r->graph && p->in.host.local_graph_data) { p->in.host.local_graph_data(p->in.host.user, r->graph); r->graph = NULL; }
                else if (r->req == p->graph_req && r->ok && r->graph && p->in.host.graph_data) {
                    p->in.host.graph_data(p->in.host.user, r->graph); r->graph = NULL;
                    if (strcmp(p->graph_msg, r->summary)) { snprintf(p->graph_msg, sizeof p->graph_msg, "%s", r->summary); p->graph_msg_at = now_ms(); }
                    if (!r->summary[0]) p->graph_msg_shown[0] = 0;                  /* the queries work again: tell again if one breaks */
                }
                break;
            case QJ_HISTORY: history_result(p, r); break;
            case QJ_ATTACHED: finish_attached(p, r); break;
            case QJ_FILETEXT: if (p->in.host.file_text && r->rows.n) p->in.host.file_text(p->in.host.user, r->rows.v[0].text, r->ok ? r->text : NULL); break;
            case QJ_IMAGE: if (p->in.host.image_result && r->rows.n) { struct ExImage *im = r->ok ? r->image : NULL; if (im) r->image = NULL; p->in.host.image_result(p->in.host.user, r->rows.v[0].text, (int)r->total, im, im ? NULL : r->summary); } break;
            case QJ_PDF: if (p->in.host.pdf_result && r->rows.n) { struct ExPdf *pd = r->ok ? r->pdf : NULL; if (pd) r->pdf = NULL; p->in.host.pdf_result(p->in.host.user, r->rows.v[0].text, pd, pd ? NULL : r->summary); } break;
            case QJ_MPV: if (p->in.host.media_result && r->rows.n) { struct ExMpv *mp = r->ok ? r->mpv : NULL; if (mp) r->mpv = NULL; p->in.host.media_result(p->in.host.user, r->rows.v[0].text, mp, mp ? NULL : r->summary); } break;
            case QJ_AUDIO: if (p->in.host.audio_result && r->rows.n) { struct ExAudioDecoder *au = r->ok ? r->audio : NULL; if (au) r->audio = NULL; p->in.host.audio_result(p->in.host.user, r->rows.v[0].text, au, au ? NULL : r->summary); } break;
            case QJ_BASE: if (p->in.host.base_result) { struct ExBaseResult *b = r->ok ? r->base : NULL; if (b) r->base = NULL; p->in.host.base_result(p->in.host.user, r->req, b, b ? NULL : r->summary); } break;
            case QJ_EXPAND:
                if (r->total == 1) { if (p->in.host.export_text) p->in.host.export_text(p->in.host.user, r->summary, r->ok ? r->text : NULL); }
                else if (r->ok && r->text && p->in.host.query_results) p->in.host.query_results(p->in.host.user, r->summary, r->text);
                break;
            default: views_result(p, r); break;
            }
        } else if (m.type == EX_MSG_INDEX_DONE && m.payload) {
            ExIndexDoneMsg *d = m.payload;
            if (d->ok) {
                p->index_ready = 1;
                if (!p->reader) p->reader = ex_index_open(p->index_path, 0, NULL, 0);
                mark_index_views_stale(p);
                p->snapshot_stale = 1; p->psug_stale = 1;
                p->graph_stale = 1; p->local_stale = 1;
            }
        }
        if (m.payload && m.free_payload) m.free_payload(m.payload);
        if (p->nwaits && !p->npending && p->index_ready) run_waiting_rename(p);   /* the next rename in line, once the one before is finished */
    }
    if (p->nwaits && !p->npending && p->index_ready) run_waiting_rename(p);
    /* asked after the results are handled, not before: a result can move or rename the open note (a rename's plan runs `host_move_file`), which closes it and frees the path
       the host handed out (ISSUES 126: a heap-use-after-free in the strcmp below, found by the real program under ASan) */
    path = p->in.host.active_path ? p->in.host.active_path(p->in.host.user) : NULL;
    ver = p->in.host.active_version ? p->in.host.active_version(p->in.host.user) : 0;
    if ((path == NULL) != (p->cur_path == NULL) || (path && p->cur_path && strcmp(path, p->cur_path))) {
        free(p->cur_path);
        p->cur_path = path ? dup_s(path) : NULL;
        views_note_changed(p);
        if (path) ex_panels_note_opened(p, path);
    }
    if (ver != p->text_version) { p->text_version = ver; p->text_seen_at = now; p->text_dirty = 1; }
    if (p->text_dirty && now - p->text_seen_at >= 300) { p->text_dirty = 0; p->views[V_OUTLINE].stale = p->views[V_FOOTNOTES].stale = p->views[V_FILEPROPS].stale = 1; }
    if (p->index_dirty_at && now - p->index_dirty_at >= 500) {
        p->index_dirty_at = 0;
        mark_index_views_stale(p);
        p->snapshot_stale = 1; p->psug_stale = 1;
        p->graph_stale = 1; p->local_stale = 1;
    }
    if (p->graph_msg[0] && strcmp(p->graph_msg, p->graph_msg_shown) && now - p->graph_msg_at >= 1200) {   /* a query that does not parse, and the user has stopped typing */
        char text[520], *q;
        size_t col = 0, last_space = 0, i;
        snprintf(p->graph_msg_shown, sizeof p->graph_msg_shown, "%s", p->graph_msg);
        snprintf(text, sizeof text, "%s\nThe graph is shown without it.", p->graph_msg);
        for (q = text, i = 0; q[i]; i++) {                                   /* lines of at most about 60 characters, so the dialog never cuts one off */
            if (q[i] == '\n') { col = 0; last_space = 0; continue; }
            if (q[i] == ' ') last_space = i;
            if (++col > 68 && last_space) { q[last_space] = '\n'; col = i - last_space; last_space = 0; }
        }
        dialog_confirm(p, "Graph filter", text, "OK", NULL, NULL, graph_msg_ok, NULL);
    }
    if (p->graph_wanted && p->graph_stale && p->index_ready && (p->graph_sent_at == 0 || now - p->graph_sent_at >= 1500)) {
        QJob *j = qjob_new(QJ_GRAPH, p->graph_req = ++p->next_req);
        if (j) j->gopts = p->graph_opts;
        p->graph_stale = 0;
        p->graph_sent_at = now;
        if (j) send_job(p, j);
    }
    if (p->local_wanted && p->local_stale && p->index_ready && (p->local_sent_at == 0 || now - p->local_sent_at >= 1500)) {
        QJob *j = qjob_new(QJ_GRAPH, p->local_req = ++p->next_req);
        if (j) { j->gopts = p->graph_opts; j->i1 = p->graph_opts.local_depth; j->a = p->local_center ? dup_s(p->local_center) : dup_s(""); }
        p->local_stale = 0;
        p->local_sent_at = now;
        if (j) send_job(p, j);
    }
    if (p->snapshot_stale && p->index_ready) {
        QJob *j = qjob_new(QJ_SNAPSHOT, ++p->next_req);
        p->snapshot_stale = 0;
        if (j) { j->include_attachments = ex_settings_get_bool(p->in.settings, "quick_switcher", "show_attachments"); send_job(p, j); }
    }
    {
        int on = ex_settings_get_bool(p->in.settings, "backlinks", "show_at_bottom") && ex_features_enabled(p->in.features, "backlinks") && p->cur_path != NULL;
        if (on != p->bottom_on) { p->bottom_on = on; p->bottom->hidden = !on; if (on) p->views[V_BACKLINKS].stale = 1; }
    }
    views_search_tick(p);
    dialog_refresh(p);
    views_refresh(p);
    if (p->prev_pending == 1 && now - p->prev_since >= 450) {
        QJob *j = qjob_new(QJ_PREVIEW, p->prev_req = ++p->next_req);
        p->prev_pending = 2;
        if (j) {
            j->a = dup_s(p->prev_target); j->b = dup_s(p->prev_heading); j->c = dup_s(p->prev_block);
            j->i1 = 1; j->text = dup_s(p->cur_path ? p->cur_path : "");
            if (p->prev_target[0] == '\x01') { memmove(j->a, j->a + 1, strlen(j->a)); j->i1 = 0; }
            send_job(p, j);
        }
    }
}

void ex_panels_file_text(ExPanels *p, const char *key) {
    QJob *j;
    if (!p || !key || !key[0]) return;
    j = qjob_new(QJ_FILETEXT, ++p->next_req);
    if (!j) return;
    j->a = dup_s(key);
    send_job(p, j);
}

void ex_panels_load_pdf(ExPanels *p, const char *path) {
    QJob *j;
    if (!p || !path || !path[0]) return;
    j = qjob_new(QJ_PDF, ++p->next_req);
    if (!j) return;
    j->a = dup_s(path);
    send_job(p, j);
}

void ex_panels_load_media(ExPanels *p, const char *path, int video) {
    QJob *j;
    if (!p || !path || !path[0]) return;
    j = qjob_new(QJ_MPV, ++p->next_req);
    if (!j) return;
    j->a = dup_s(path);
    j->i1 = video;
    send_job(p, j);
}

void ex_panels_load_audio(ExPanels *p, const char *path, struct ExPlayer *player) {
    QJob *j;
    if (!p || !path || !path[0]) return;
    j = qjob_new(QJ_AUDIO, ++p->next_req);
    if (!j) return;
    j->a = dup_s(path);
    j->ptr = player;
    send_job(p, j);
}

void ex_panels_load_image(ExPanels *p, const char *path, int svg_width) {
    QJob *j;
    if (!p || !path || !path[0]) return;
    j = qjob_new(QJ_IMAGE, ++p->next_req);
    if (!j) return;
    j->a = dup_s(path);
    j->i1 = svg_width;
    send_job(p, j);
}

unsigned long ex_panels_run_base(ExPanels *p, const char *text, size_t len, size_t view, const char *this_path) {
    QJob *j;
    if (!p || !p->index_ready) return 0;
    j = qjob_new(QJ_BASE, ++p->next_req);
    if (!j) return 0;
    j->a = dup_s(this_path ? this_path : "");
    j->text = malloc(len + 1);
    if (!j->text) { free(j->a); free(j); return 0; }
    memcpy(j->text, text, len); j->text[len] = 0; j->len = len; j->i1 = (int)view;
    send_job(p, j);
    return j->req;
}

void ex_panels_pointer(ExPanels *p, ExWidget *root, float x, float y, int ctrl) {
    ExWidget *w;
    char target[300] = "", heading[200] = "", block[100] = "";
    const char *need = NULL;
    int found = 0;
    if (p->overlay || !ex_features_enabled(p->in.features, "page_preview")) { preview_hide(p); return; }
    w = ex_ui_widget_at(root, x, y);
    if (w && w->type == EX_WIDGET_LIST) {
        long row = ex_list_row_at(w, x, y);
        const ExListRow *r = row >= 0 ? ex_list_row(w, row) : NULL;
        int i;
        for (i = 0; r && i < V_COUNT; i++) {
            View *v = &p->views[i];
            if ((w == v->list) && i == V_OUTLINE && p->cur_path && r->text && r->text[0]) {   /* a heading of the open note */
                snprintf(target, sizeof target, "\x01%s", p->cur_path);
                snprintf(heading, sizeof heading, "%s", r->text);
                need = "ctrl_required_outline";
                found = 1;
            } else if ((w == v->list || w == v->list2) && (i == V_BACKLINKS || i == V_OUTGOING || i == V_BOOKMARKS) && r->key && strstr(r->key, ".md")) {
                snprintf(target, sizeof target, "\x01%s", r->key);
                need = i == V_BOOKMARKS ? "ctrl_required_bookmarks" : "ctrl_required_links_panels";
                found = 1;
            }
        }
    } else if (w && w->type == EX_WIDGET_TREE) {                  /* a note of the file explorer */
        const ExNode *n = ex_tree_node_at(p->ui, w, y, 0);
        if (n && !n->is_dir && n->kind == EX_KIND_MARKDOWN) { snprintf(target, sizeof target, "\x01%s", n->rel); need = "ctrl_required_files"; found = 1; }
    } else if (w && w->type == EX_WIDGET_BUTTON && w->tag && w->on_mouse && p->in.ws) {   /* a tab header */
        const ExTab *t = ex_ws_tab(p->in.ws, w->tag);
        if (t && t->path && strstr(t->path, ".md")) { snprintf(target, sizeof target, "\x01%s", t->path); need = "ctrl_required_tab_header"; found = 1; }
    } else if (w && w->type == EX_WIDGET_READING) {
        char t[300];
        if (ex_reading_internal_link_at(w, x, y, t, sizeof t)) {
            char *hash = strchr(t, '#');
            if (hash) { *hash++ = 0; if (*hash == '^') snprintf(block, sizeof block, "%s", hash + 1); else snprintf(heading, sizeof heading, "%s", hash); }
            snprintf(target, sizeof target, "%s", t);
            need = "ctrl_required_reading_view"; found = 1;
        }
    } else if (w && w->type == EX_WIDGET_GRAPH) {                 /* a note's node in the graph */
        int kind = 0;
        const char *hp = ex_graphview_hover_path(w, &kind);
        if (hp && kind == EX_GRAPH_NOTE) { snprintf(target, sizeof target, "\x01%s", hp); need = "ctrl_required_graph"; found = 1; }
    } else if (w && w->type == EX_WIDGET_EDITOR && w->editor && ex_ui_renderer(p->ui)) {
        if (ex_editor_link_at(w->editor, ex_ui_renderer(p->ui), x, y, target, sizeof target, heading, sizeof heading, block, sizeof block) && target[0] && !strstr(target, "://") && strncmp(target, "mailto:", 7)) { need = "ctrl_required_editing_view"; found = 1; }   /* a web address has no preview */
    }
    if (found && need && ex_settings_get_bool(p->in.settings, "page_preview", need) && !ctrl) found = 0;
    if (!found) { if (p->prev_target[0] || p->preview) preview_hide(p); return; }
    {
        char key[700];
        snprintf(key, sizeof key, "%s|%s|%s", target, heading, block);
        if (p->prev_target[0] && !strcmp(key, p->prev_key)) return;
        preview_hide(p);
        snprintf(p->prev_key, sizeof p->prev_key, "%s", key);
        snprintf(p->prev_target, sizeof p->prev_target, "%s", target);
        snprintf(p->prev_heading, sizeof p->prev_heading, "%s", heading);
        snprintf(p->prev_block, sizeof p->prev_block, "%s", block);
        p->prev_pending = 1; p->prev_since = now_ms(); p->prev_x = x; p->prev_y = y;
    }
}

/* ---- link suggestions for [[ ---- */

static int strcasecmp_ascii(const char *a, const char *b) {
    for (; *a && *b; a++, b++) { char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a, y = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b; if (x != y) return 1; }
    return *a != *b;
}

/* What an item names, so that the application can write the link the settings ask for when it is chosen (W8). */
static void suggest_names(ExLinkSuggestion *o, int kind, const char *path, const char *sub, const char *alias) {
    o->kind = kind;
    snprintf(o->path, sizeof o->path, "%s", path ? path : "");
    snprintf(o->sub, sizeof o->sub, "%s", sub ? sub : "");
    snprintf(o->alias, sizeof o->alias, "%s", alias ? alias : "");
}

static void suggest_fill(ExLinkSuggestion *o, const char *label, const char *insert, const char *detail) {
    memset(o, 0, sizeof *o);
    snprintf(o->label, sizeof o->label, "%s", label);
    snprintf(o->insert, sizeof o->insert, "%s", insert);
    snprintf(o->detail, sizeof o->detail, "%s", detail ? detail : "");
}

/* The suggestions of a property's box (W6e), from the snapshot the service thread made: kind 0 names, 1 values of `name`, 2 the type the vault gives `name` (out[0].type, 1 hit, or 0). The
 * snapshot is asked for again when the notes changed since, and the answer comes while the box is open: the box asks again every frame it is drawn, from memory. */
size_t ex_panels_suggest_props(void *panels, int kind, const char *name, const char *query, const char *const *skip, size_t nskip, ExPropHit *out, size_t max) {
    ExPanels *p = panels;
    if (!p) return 0;
    if (p->index_ready && !p->psug_pending && (p->psug_stale || !p->psug)) {
        QJob *j = qjob_new(QJ_PROPSUGGEST, ++p->next_req);
        if (j) { p->psug_pending = 1; p->psug_stale = 0; send_job(p, j); }
    }
    if (!p->psug) return 0;
    if (kind == 0) return ex_propsuggest_names(p->psug, query, skip, nskip, out, max);
    if (kind == 1) return ex_propsuggest_values(p->psug, name, query, skip, nskip, out, max);
    if (kind == 2 && max) { int t = ex_propsuggest_type(p->psug, name); if (t < 0) return 0; memset(&out[0], 0, sizeof out[0]); out[0].type = t; return 1; }
    if (kind == 3) { ex_propsuggest_learn(p->psug, name, nskip > 0 ? (int)nskip - 1 : 0, query); return 0; }   /* a value just written: offered at once (ISSUES 114 a) */
    return 0;
}

int ex_panels_alias_path(ExPanels *p, const char *target, char *out, size_t cap) {
    const char *path = p && p->snapshot ? ex_switcher_alias(p->snapshot, target) : NULL;
    if (!path || !cap) return 0;
    snprintf(out, cap, "%s", path);
    return 1;
}

size_t ex_panels_suggest_links(void *panels, const char *query, ExLinkSuggestion *out, size_t max) {
    ExPanels *p = panels;
    const char *hash;
    size_t n = 0, i;
    int md = query[0] == '\x02';                                    /* typed after "](": a path from the vault, not a name */
    if (md) query++;
    hash = md ? NULL : strchr(query, '#');
    if (hash) {                                                       /* Note#Heading, Note#^block, or #Heading in this note */
        char note[300], path[400] = "", *text;
        size_t len = 0, nl = (size_t)(hash - query);
        int blocks = hash[1] == '^';
        const char *want = hash + 1 + (blocks ? 1 : 0);
        snprintf(note, sizeof note, "%.*s", (int)(nl < sizeof note - 1 ? nl : sizeof note - 1), query);
        if (!note[0]) { if (p->cur_path) snprintf(path, sizeof path, "%s", p->cur_path); }
        else if (p->snapshot) {
            ExSwitchItem it[4];
            size_t k, c = ex_switcher_query(p->snapshot, note, NULL, 0, 4, it);
            for (k = 0; k < c; k++) if (it[k].is_note && !it[k].via_alias && !strcasecmp_ascii(it[k].label, note)) { snprintf(path, sizeof path, "%s", it[k].path); break; }
            if (!path[0] && c && it[0].is_note) snprintf(path, sizeof path, "%s", it[0].path);
        }
        if (!path[0] || !p->in.host.read_text) return 0;
        text = p->in.host.read_text(p->in.host.user, path, &len);
        if (!text) return 0;
        if (!blocks) {
            ExOutlineItem *h;
            size_t nh;
            if (ex_outline(text, len, &h, &nh) == 0) {
                for (i = 0; i < nh && n < max; i++) {
                    char ins[420];
                    if (want[0] && ex_fuzzy_score(want, h[i].text) < 0) continue;
                    char sub[200];
                    snprintf(ins, sizeof ins, "%s#%s", note, h[i].text);
                    snprintf(sub, sizeof sub, "#%s", h[i].text);
                    suggest_fill(&out[n], h[i].text, ins, "heading");
                    suggest_names(&out[n], note[0] ? 1 : 3, path, sub, NULL);         /* a heading or block of this very note: kind 3, written as use_wikilinks asks (ISSUES 119 i) */
                    n++;
                }
                ex_outline_free(h, nh);
            }
        } else {
            ExExtract *x = ex_extract(text, len);
            if (x) {
                for (i = 0; i < x->nblocks && n < max; i++) {
                    char ins[420];
                    if (want[0] && ex_fuzzy_score(want, x->blocks[i].id) < 0) continue;
                    char sub[200];
                    snprintf(ins, sizeof ins, "%s#^%s", note, x->blocks[i].id);
                    snprintf(sub, sizeof sub, "#^%s", x->blocks[i].id);
                    suggest_fill(&out[n], x->blocks[i].id, ins, "block");
                    suggest_names(&out[n], note[0] ? 1 : 3, path, sub, NULL);         /* a heading or block of this very note: kind 3, written as use_wikilinks asks (ISSUES 119 i) */
                    n++;
                }
                ex_extract_free(x);
            }
        }
        free(text);
        return n;
    }
    if (!p->snapshot) return 0;
    {
        ExSwitchItem it[8];
        size_t c = ex_switcher_query(p->snapshot, query, (const char *const *)p->recent, p->nrecent, max < 8 ? max : 8, it);
        for (i = 0; i < c && n < max; i++) {
            char title[300], ins[620], detail[420];
            const char *slash = strrchr(it[i].path, '/');
            note_title(it[i].path, title, sizeof title);
            if (md) {                                                 /* [text](Folder/Note.md): spaces and brackets are written %20 and so on */
                const char *q;
                size_t o = 0;
                if (it[i].via_alias) continue;
                for (q = it[i].path; *q && o + 4 < sizeof ins; q++) {
                    if (*q == ' ' || *q == '(' || *q == ')' || *q == '%' || *q == '<' || *q == '>') o += (size_t)snprintf(ins + o, sizeof ins - o, "%%%02X", (unsigned char)*q);
                    else ins[o++] = *q;
                }
                ins[o] = 0;
                suggest_fill(&out[n], it[i].is_note ? title : it[i].path, ins, slash ? it[i].path : "");
                suggest_names(&out[n], 2, it[i].path, NULL, NULL);
                n++;
                continue;
            }
            if (!it[i].is_note) snprintf(ins, sizeof ins, "%s", slash ? slash + 1 : it[i].path);
            else if (it[i].via_alias) snprintf(ins, sizeof ins, "%s|%s", title, it[i].label);
            else snprintf(ins, sizeof ins, "%s", title);
            snprintf(detail, sizeof detail, "%s", it[i].via_alias ? "alias" : slash ? it[i].path : "");
            if (!it[i].is_note) snprintf(detail, sizeof detail, "file");
            suggest_fill(&out[n], it[i].via_alias ? it[i].label : (it[i].is_note ? title : it[i].path), ins, detail);
            suggest_names(&out[n], 1, it[i].path, NULL, it[i].via_alias ? it[i].label : NULL);
            n++;
        }
    }
    return n;
}

/* ---- commands and features ---- */

static void cmd_switcher(void *u) { ex_panels_open_switcher(u); }
static void cmd_palette(void *u) { ex_panels_open_palette(u); }
static void cmd_show_search(void *u) { views_show(u, V_SEARCH); }
static void cmd_show_files(void *u) { views_show(u, V_FILES); }
static void cmd_show_bookmarks(void *u) { views_show(u, V_BOOKMARKS); }
static void cmd_show_backlinks(void *u) { views_show(u, V_BACKLINKS); }
static void cmd_show_outgoing(void *u) { views_show(u, V_OUTGOING); }
static void cmd_show_tags(void *u) { views_show(u, V_TAGS); }
static void cmd_show_props(void *u) { views_show(u, V_PROPS); }
static void cmd_show_outline(void *u) { views_show(u, V_OUTLINE); }
static void cmd_show_fileprops(void *u) { views_show(u, V_FILEPROPS); }
static void cmd_show_footnotes(void *u) { views_show(u, V_FOOTNOTES); }
static int has_note(void *u) { return ((ExPanels *)u)->cur_path != NULL; }
static int has_index(void *u) { return ((ExPanels *)u)->index_ready; }

static void cmd_toggle_backlinks_doc(void *u) {
    ExPanels *p = u;
    int on = ex_settings_get_bool(p->in.settings, "backlinks", "show_at_bottom");
    ex_settings_set_bool(p->in.settings, "backlinks", "show_at_bottom", !on);
    if (p->in.host.message) p->in.host.message(p->in.host.user, !on ? "Backlinks are shown at the bottom of notes." : "Backlinks are hidden at the bottom of notes.");
}

static void cmd_random(void *u) {
    ExPanels *p = u;
    unsigned long long st = (unsigned long long)now_ms() * 2654435761ull + 12345;
    char *path;
    if (!p->reader) p->reader = ex_index_open(p->index_path, 0, NULL, 0);
    path = p->reader ? ex_random_note(p->reader, p->cur_path, &st) : NULL;
    if (path) { panels_open_note(p, path, (size_t)-1, 0); free(path); }
    else if (p->in.host.message) p->in.host.message(p->in.host.user, "There is no note to open.");
}

static void cmd_rename(void *u) {
    ExPanels *p = u;
    const ExNode *n = NULL;
    ExWidget *tree = p->in.files ? ex_ui_focus(p->ui) : NULL;
    if (tree && tree->type == EX_WIDGET_TREE) n = ex_tree_selected(tree);
    if (n && n->rel && n->rel[0]) ex_panels_rename_file(p, n->rel);
    else if (p->cur_path) ex_panels_rename_file(p, p->cur_path);
}

void panels_move_done(ExPanels *p, const char *folder, void *arg) {
    char to[600], *slash;
    const char *from = arg, *base;
    slash = strrchr(from, '/');
    base = slash ? slash + 1 : from;
    while (*folder == '/') folder++;
    if (folder[0]) snprintf(to, sizeof to, "%s%s%s", folder, folder[strlen(folder) - 1] == '/' ? "" : "/", base);
    else snprintf(to, sizeof to, "%s", base);
    if (strcmp(to, from)) {
        ExPathInfo info;
        char abs[1200];
        snprintf(abs, sizeof abs, "%s/%s", p->root, to);
        if (ex_platform_path_info(abs, &info) == 0) { if (p->in.host.message) p->in.host.message(p->in.host.user, "Something with that name already exists there."); return; }
        do_rename_flow(p, from, to);
    }
}

void ex_panels_move_file_prompt(ExPanels *p, const char *path) {
    char initial[512] = "";
    const char *slash = strrchr(path, '/');
    free(p->dialog_arg_text);
    p->dialog_arg_text = dup_s(path);
    if (slash) snprintf(initial, sizeof initial, "%.*s", (int)(slash - path), path);
    dialog_prompt(p, "Move to folder", "Folder (from the vault; empty for the top)", initial, panels_move_done, p->dialog_arg_text);
}

static void cmd_move(void *u) {
    ExPanels *p = u;
    char *slash;
    if (!p->cur_path) return;
    free(p->dialog_arg_text);
    p->dialog_arg_text = dup_s(p->cur_path);
    slash = strrchr(p->cur_path, '/');
    {
        char initial[512] = "";
        if (slash) snprintf(initial, sizeof initial, "%.*s", (int)(slash - p->cur_path), p->cur_path);
        dialog_prompt(p, "Move current file", "Folder (from the vault; empty for the top)", initial, panels_move_done, p->dialog_arg_text);
    }
}

static void cmd_bookmark(void *u) {
    ExPanels *p = u;
    ExBookmark b;
    memset(&b, 0, sizeof b);
    if (!p->cur_path) return;
    b.type = EX_BM_NOTE; b.path = p->cur_path;
    ex_bookmarks_add(p->bookmarks, &b, 0);
    views_bookmarks_changed(p);
    if (p->in.host.message) p->in.host.message(p->in.host.user, "Note bookmarked.");
}

static void cmd_bookmark_heading(void *u) {
    ExPanels *p = u;
    size_t len = 0, caret = p->in.host.caret_offset ? p->in.host.caret_offset(p->in.host.user) : (size_t)-1, n, i;
    char *text = p->in.host.active_text ? p->in.host.active_text(p->in.host.user, &len) : NULL;
    ExOutlineItem *h;
    if (!text || !p->cur_path) { free(text); return; }
    if (ex_outline(text, len, &h, &n) == 0) {
        long best = -1;
        for (i = 0; i < n; i++) if (h[i].start <= caret) best = (long)i;
        if (best >= 0) {
            ExBookmark b;
            memset(&b, 0, sizeof b);
            b.type = EX_BM_HEADING; b.path = p->cur_path; b.heading = h[best].text; b.title = h[best].text;
            ex_bookmarks_add(p->bookmarks, &b, 0);
            views_bookmarks_changed(p);
            if (p->in.host.message) p->in.host.message(p->in.host.user, "Heading bookmarked.");
        } else if (p->in.host.message) p->in.host.message(p->in.host.user, "The caret is not under a heading.");
        ex_outline_free(h, n);
    }
    free(text);
}

static void cmd_bookmark_block(void *u) {
    ExPanels *p = u;
    size_t len = 0, caret = p->in.host.caret_offset ? p->in.host.caret_offset(p->in.host.user) : (size_t)-1, i;
    char *text = p->in.host.active_text ? p->in.host.active_text(p->in.host.user, &len) : NULL;
    ExExtract *x;
    if (!text || !p->cur_path) { free(text); return; }
    x = ex_extract(text, len);
    if (x) {
        int done = 0;
        for (i = 0; i < x->nblocks; i++) if (caret >= x->blocks[i].start && caret <= x->blocks[i].end) {
            ExBookmark b;
            memset(&b, 0, sizeof b);
            b.type = EX_BM_BLOCK; b.path = p->cur_path; b.block = x->blocks[i].id; b.title = x->blocks[i].id;
            ex_bookmarks_add(p->bookmarks, &b, 0);
            views_bookmarks_changed(p);
            done = 1;
            break;
        }
        if (p->in.host.message) p->in.host.message(p->in.host.user, done ? "Block bookmarked." : "The caret is not in a block with an id (^id at the end of it).");
        ex_extract_free(x);
    }
    free(text);
}

static void cmd_bookmark_search(void *u) {
    ExPanels *p = u;
    char *q = field_text_of(p->search_doc);
    ExBookmark b;
    memset(&b, 0, sizeof b);
    if (q && q[0]) { b.type = EX_BM_SEARCH; b.query = q; ex_bookmarks_add(p->bookmarks, &b, 0); views_bookmarks_changed(p); }
    free(q);
}

static void cmd_bookmark_remove(void *u) {
    ExPanels *p = u;
    size_t i;
    for (i = ex_bookmarks_count(p->bookmarks); i > 0; i--) {
        const ExBookmark *b = ex_bookmarks_at(p->bookmarks, i - 1);
        if (b->path && p->cur_path && !strcmp(b->path, p->cur_path)) ex_bookmarks_remove(p->bookmarks, b->id);
    }
    views_bookmarks_changed(p);
}

static void cmd_bookmark_all_tabs(void *u) {
    ExPanels *p = u;
    size_t i;
    for (i = 0; i < ex_ws_tab_count(p->in.ws); i++) {
        const ExTab *t = ex_ws_tab(p->in.ws, ex_ws_tab_at(p->in.ws, i));
        if (t && t->path[0] && !strcmp(t->view, "note")) { ExBookmark b; memset(&b, 0, sizeof b); b.type = EX_BM_NOTE; b.path = (char *)t->path; ex_bookmarks_add(p->bookmarks, &b, 0); }
    }
    views_bookmarks_changed(p);
}

void ex_panels_register(ExPanels *p) {
    static const struct { const char *id, *label; } F[] = {
        {"search", "Search"}, {"bookmarks", "Bookmarks"}, {"backlinks", "Backlinks"}, {"outgoing_links", "Outgoing links"}, {"tags_view", "Tags view"},
        {"properties_view", "Properties view"}, {"outline", "Outline"}, {"footnotes", "Footnotes"}, {"quick_switcher", "Quick switcher"},
        {"command_palette", "Command palette"}, {"random_note", "Random note"}, {"page_preview", "Page preview"}};
    size_t i;
    ExCommands *c = p->in.commands;
    for (i = 0; i < sizeof F / sizeof F[0]; i++) ex_features_register(p->in.features, F[i].id, F[i].label, on_feature, p);
    views_features(p);
    ex_commands_bind(c, "quick-switcher.open-quick-switcher", cmd_switcher, NULL, p);
    ex_commands_bind(c, "command-palette.open-command-palette", cmd_palette, NULL, p);
    ex_commands_bind(c, "search.search-in-all-files", cmd_show_search, NULL, p);
    ex_commands_bind(c, "files.show-file-explorer", cmd_show_files, NULL, p);
    ex_commands_bind(c, "bookmarks.show-bookmarks", cmd_show_bookmarks, NULL, p);
    ex_commands_bind(c, "backlinks.show-backlinks", cmd_show_backlinks, NULL, p);
    ex_commands_bind(c, "backlinks.open-backlinks-for-the-current-note", cmd_show_backlinks, has_note, p);
    ex_commands_bind(c, "backlinks.toggle-backlinks-in-document", cmd_toggle_backlinks_doc, NULL, p);
    ex_commands_bind(c, "outgoing-links.show-outgoing-links", cmd_show_outgoing, NULL, p);
    ex_commands_bind(c, "outgoing-links.open-outgoing-links-for-the-current-file", cmd_show_outgoing, has_note, p);
    ex_commands_bind(c, "tags-view.show-tags", cmd_show_tags, NULL, p);
    ex_commands_bind(c, "properties-view.show-all-properties", cmd_show_props, NULL, p);
    ex_commands_bind(c, "properties-view.show-file-properties", cmd_show_fileprops, has_note, p);
    ex_commands_bind(c, "outline.show-outline", cmd_show_outline, NULL, p);
    ex_commands_bind(c, "outline.open-outline-of-the-current-file", cmd_show_outline, has_note, p);
    ex_commands_bind(c, "footnotes.show-footnotes", cmd_show_footnotes, NULL, p);
    ex_commands_bind(c, "random-note.open-random-note", cmd_random, has_index, p);
    ex_commands_bind(c, "app.rename-file", cmd_rename, has_note, p);
    ex_commands_bind(c, "app.move-current-file-to-another-folder", cmd_move, has_note, p);
    ex_commands_bind(c, "bookmarks.bookmark", cmd_bookmark, has_note, p);
    ex_commands_bind(c, "bookmarks.bookmark-heading-under-cursor", cmd_bookmark_heading, has_note, p);
    ex_commands_bind(c, "bookmarks.bookmark-block-under-cursor", cmd_bookmark_block, has_note, p);
    ex_commands_bind(c, "bookmarks.bookmark-current-search", cmd_bookmark_search, NULL, p);
    ex_commands_bind(c, "bookmarks.remove-bookmark-for-the-current-file", cmd_bookmark_remove, has_note, p);
    ex_commands_bind(c, "bookmarks.bookmark-all-tabs", cmd_bookmark_all_tabs, NULL, p);
}
