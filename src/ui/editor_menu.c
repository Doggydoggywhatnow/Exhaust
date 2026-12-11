/* The context menu of text (W3): spelling suggestions, links, and cut, copy, paste and select all, in a note editor, a plain text field, the
 * title and the reading view. Spec: docs/formats.md, "The context menu (W3)". The menu is the application's popup (ex_panels_popup); what only
 * the application can do (the dictionary, following a link, the clipboard) comes through ExEditorMenuHost. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exhaust_spell.h"
#include "panels_internal.h"

enum { M_SUG0 = 1, M_SUG_N = 5, M_ADD = 10, M_IGNORE, M_OPEN = 20, M_COPY_LINK, M_CUT = 30, M_COPY, M_PASTE, M_PASTE_PLAIN, M_SELECT_ALL, M_EDIT_NOTE = 40, M_TBL_INSERT = 50, M_TBL_SUB_ROW, M_TBL_SUB_COL,
       M_TBL = 60 /* M_TBL + an ExTableCmd: one of the table's edits */, M_FMT_SUB = 140, M_FMT = 150 /* M_FMT + an ExFormat (ISSUES 100) */ };

/* The menu that is open (there is only ever one popup). The strings of the entries live here until the popup is closed. */
static struct {
    ExWidget *root, *w;
    ExEditorContext c;
    char sug[M_SUG_N][EX_SPELL_WORD_MAX], lab[M_SUG_N][EX_SPELL_WORD_MAX + 8];       /* the word to put in, and its label cut to the room of the menu */
    size_t nsug;
    char target[300], heading[160], block[120], full[600];
    float x, y;                                                                     /* where the menu opened: a submenu opens beside it */                          /* the link under the menu: its parts, and as written (Note#Heading) */
} g;

void ex_panels_set_editor_menu_host(ExPanels *p, const ExEditorMenuHost *h) {
    memset(&p->emhost, 0, sizeof p->emhost);
    if (h) p->emhost = *h;
}

static int in_tree(const ExWidget *n, const ExWidget *w) {
    for (; n; n = n->next) if (n == w || in_tree(n->first_child, w)) return 1;
    return 0;
}

/* The link as it is written: "Note", "Note#Heading" or "Note#^block". */
static void link_text(void) {
    size_t n = (size_t)snprintf(g.full, sizeof g.full, "%s", g.target);
    if (g.heading[0] && n < sizeof g.full) n += (size_t)snprintf(g.full + n, sizeof g.full - n, "#%s", g.heading);
    if (g.block[0] && n < sizeof g.full) snprintf(g.full + n, sizeof g.full - n, "#%s%s", g.block[0] == '^' ? "" : "^", g.block);
}

/* The Row and Column submenus of a table: the edits a spreadsheet keeps one level down (move, duplicate, align). Only those that apply. */
static void menu_done(ExPanels *p, int id, void *arg);
static void table_submenu(ExPanels *p, ExEditor *e, int column) {
    static const struct { const char *label; int act; int sep; } rows[] = {
        {"Duplicate row", EX_TBL_DUP_ROW, 0}, {"Move row up", EX_TBL_MOVE_ROW_UP, 1}, {"Move row down", EX_TBL_MOVE_ROW_DOWN, 0}},
    cols[] = {
        {"Duplicate column", EX_TBL_DUP_COL, 0}, {"Move column left", EX_TBL_MOVE_COL_LEFT, 1}, {"Move column right", EX_TBL_MOVE_COL_RIGHT, 0},
        {"Align left", EX_TBL_ALIGN_LEFT, 1}, {"Align center", EX_TBL_ALIGN_CENTER, 0}, {"Align right", EX_TBL_ALIGN_RIGHT, 0}};
    PopupItem items[8];
    size_t n = 0, i, k = column ? sizeof cols / sizeof cols[0] : sizeof rows / sizeof rows[0];
    int sep = 0;
    for (i = 0; i < k; i++) {
        const char *l = column ? cols[i].label : rows[i].label;
        int act = column ? cols[i].act : rows[i].act, s = column ? cols[i].sep : rows[i].sep;
        sep |= s;
        if (!ex_editor_table_can(e, (ExTableCmd)act)) continue;
        { PopupItem it = {l, EX_ICON_NONE, M_TBL + act, 0, sep && n > 0, 0, NULL}; items[n++] = it; }
        sep = 0;
    }
    if (n) dialog_popup(p, g.x + (float)ex_px(ex_ui_renderer(p->ui), 200), g.y, items, n, menu_done, NULL);
}

/* The Format submenu (ISSUES 100): the inline styles of the selection or the word at the caret, as the commands of the palette make them. */
static void format_submenu(ExPanels *p) {
    static const struct { const char *label; int fmt; int sep; } f[] = {
        {"Bold", EX_FMT_BOLD, 0}, {"Italic", EX_FMT_ITALIC, 0}, {"Strikethrough", EX_FMT_STRIKE, 0}, {"Highlight", EX_FMT_HIGHLIGHT, 0},
        {"Code", EX_FMT_CODE, 1}, {"Math", EX_FMT_INLINE_MATH, 0}, {"Comment", EX_FMT_COMMENT, 0}, {"Clear formatting", EX_FMT_CLEAR, 1}};
    PopupItem items[8];
    size_t i;
    for (i = 0; i < sizeof f / sizeof f[0]; i++) { PopupItem it = {f[i].label, EX_ICON_NONE, M_FMT + f[i].fmt, 0, f[i].sep, 0, NULL}; items[i] = it; }
    dialog_popup(p, g.x + (float)ex_px(ex_ui_renderer(p->ui), 200), g.y, items, i, menu_done, NULL);
}

static void menu_done(ExPanels *p, int id, void *arg) {
    const ExEditorMenuHost *h = &p->emhost;
    ExEditor *e;
    ExRenderer *r = ex_ui_renderer(p->ui);
    (void)arg;
    if (!g.w || !in_tree(g.root, g.w)) return;                                    /* the window changed under the menu: nothing is done */
    ex_ui_set_focus(p->ui, g.w);
    if (id == M_EDIT_NOTE) { if (h->edit_note) h->edit_note(h->user); return; }
    if (id == M_OPEN || id == M_COPY_LINK) {
        if (id == M_OPEN) { if (h->open_link) h->open_link(h->user, g.full, g.heading, g.block); }       /* the target as written, "f.pdf#page=3" included */
        else if (h->copy_text) h->copy_text(h->user, g.full);
        return;
    }
    e = g.w->editor;
    if (!e) return;
    if (id >= M_SUG0 && id < M_SUG0 + M_SUG_N && (size_t)(id - M_SUG0) < g.nsug) {
        const char *with = g.sug[id - M_SUG0];
        size_t ws = g.c.word_start, we = g.c.word_end, len = strlen(with);
        ExDoc *doc = ex_editor_doc(e);
        char now[64];
        ExChange c;
        ExSel after;
        if (ex_buffer_read(ex_doc_buffer(doc), ws, now, we - ws) != we - ws || memcmp(now, g.c.word, we - ws) != 0) return;   /* the text moved on: not the word the menu was about */
        c.offset = ws; c.remove_len = we - ws; c.text = with; c.text_len = len;
        after.anchor = after.head = ws + len;
        ex_doc_apply(doc, &c, 1, 0, &after, 1);
        return;
    }
    switch (id) {
    case M_ADD: case M_IGNORE:
        if (h->spell_word && g.c.misspelled) h->spell_word(h->user, g.c.word, strlen(g.c.word), id == M_ADD);
        break;
    case M_CUT: ex_editor_perform(e, r, EX_ACT_CUT, 0); break;
    case M_COPY: ex_editor_perform(e, r, EX_ACT_COPY, 0); break;
    case M_PASTE: ex_editor_perform(e, r, EX_ACT_PASTE, 0); break;
    case M_PASTE_PLAIN: ex_editor_perform(e, r, EX_ACT_PASTE_PLAIN, 0); break;
    case M_SELECT_ALL: ex_editor_perform(e, r, EX_ACT_SELECT_ALL, 0); break;
    case M_TBL_INSERT: ex_editor_format(e, EX_FMT_TABLE); break;              /* the same edits as the commands of the palette (ISSUES 134) */
    case M_TBL_SUB_ROW: case M_TBL_SUB_COL: table_submenu(p, e, id == M_TBL_SUB_COL); break;
    case M_FMT_SUB: format_submenu(p); break;
    default:
        if (id >= M_FMT && id < M_FMT + EX_FMT_COUNT) { ex_editor_format(e, (ExFormat)(id - M_FMT)); break; }
        if (id >= M_TBL && id < M_TBL + EX_TBL_COUNT) ex_editor_table(e, (ExTableCmd)(id - M_TBL));
        break;
    }
}

int ex_panels_editor_menu(ExPanels *p, ExWidget *root, ExWidget *w, float x, float y, int pointer) {
    PopupItem items[32];
    size_t n = 0, i;
    ExRenderer *r;
    const ExEditorMenuHost *h = &p->emhost;
    if (!p || !w || !root || ex_panels_modal(p)) return 0;
    r = ex_ui_renderer(p->ui);
    memset(&g, 0, sizeof g);
    g.root = root; g.w = w;
#define ITEM(label, icon, id, sep) do { PopupItem it_ = {label, icon, id, 0, sep, 0, NULL}; items[n++] = it_; } while (0)
#define ITEM_DANGER(label, icon, id, sep) do { PopupItem it_ = {label, icon, id, 1, sep, 0, NULL}; items[n++] = it_; } while (0)
    if (w->type == EX_WIDGET_READING && w->reading) {
        if (pointer && ex_reading_internal_link_at(w, x, y, g.target, sizeof g.target) && g.target[0]) {
            snprintf(g.full, sizeof g.full, "%s", g.target);                       /* the reading view gives the link as written already */
            ITEM("Open link", EX_ICON_LINKS, M_OPEN, 0); ITEM("Copy link", EX_ICON_COPY, M_COPY_LINK, 0);
        }
        if (h->edit_note) ITEM("Edit this note", EX_ICON_MODE, M_EDIT_NOTE, n > 0);
        if (!n) return 0;
        if (!pointer) { x = w->x + (float)ex_px(r, 24); y = w->y + (float)ex_px(r, 24); }
    } else if (w->type == EX_WIDGET_EDITOR && w->editor) {
        ExEditorContext *c = &g.c;
        ex_ui_set_focus(p->ui, w);                                                   /* a right click gives the text the keyboard focus */
        if (!ex_editor_context_at(w->editor, r, x, y, pointer, c)) return 0;
        if (!pointer) { float cx, cy, cw, ch; ex_editor_caret_rect(w->editor, r, &cx, &cy, &cw, &ch); x = cx; y = cy + ch; }
        if (c->misspelled) {
            if (!c->readonly && h->suggest) {
                g.nsug = h->suggest(h->user, c->word, strlen(c->word), g.sug, M_SUG_N);
                if (g.nsug > M_SUG_N) g.nsug = M_SUG_N;
                {
                    ExFont *font = ex_font_role(ex_renderer_fonts(r), EX_FONT_ROLE_INTERFACE, 0, 0);
                    for (i = 0; i < g.nsug; i++) {
                        if (font) ex_text_fit(r, font, (float)ex_px(r, 16), g.sug[i], strlen(g.sug[i]), (float)ex_px(r, 200), g.lab[i], sizeof g.lab[i]);
                        else snprintf(g.lab[i], sizeof g.lab[i], "%s", g.sug[i]);
                        { PopupItem it_ = {g.lab[i], EX_ICON_NONE, M_SUG0 + (int)i, 0, 0, 0, g.sug[i]}; items[n++] = it_; }   /* the whole word for a screen reader */
                    }
                }
            }
            if (h->spell_word) { ITEM("Add to dictionary", EX_ICON_BOOK, M_ADD, n > 0); ITEM("Ignore", EX_ICON_NONE, M_IGNORE, 0); }
        }
        if (c->has_link) {
            snprintf(g.target, sizeof g.target, "%s", c->target); snprintf(g.heading, sizeof g.heading, "%s", c->heading); snprintf(g.block, sizeof g.block, "%s", c->block);
            link_text();
            if (h->open_link) ITEM("Open link", EX_ICON_LINKS, M_OPEN, n > 0);
            if (h->copy_text) ITEM("Copy link", EX_ICON_COPY, M_COPY_LINK, !h->open_link && n > 0);
        }
        {
            size_t first = n;
            if (c->has_selection && !c->readonly) ITEM("Cut", EX_ICON_NONE, M_CUT, n > 0 && n == first);
            if (c->has_selection) ITEM("Copy", EX_ICON_COPY, M_COPY, n > 0 && n == first);
            if (!c->readonly && ex_editor_can_paste(w->editor)) { ITEM("Paste", EX_ICON_CLIPBOARD, M_PASTE, n > 0 && n == first); ITEM("Paste as plain text", EX_ICON_CLIPBOARD, M_PASTE_PLAIN, 0); }   /* nothing to paste: no entry (ISSUES 100) */
            ITEM("Select all", EX_ICON_NONE, M_SELECT_ALL, n > 0 && n == first);
        }
        if (!c->readonly && ex_editor_mode(w->editor) != EX_EDITOR_PLAIN) {         /* a note: a table is made from here, and a table's rows and columns are edited (ISSUES 134) */
            ExEditor *e = w->editor;
            if (ex_editor_table_can(e, EX_TBL_ROW_BELOW)) {                     /* a table: the edits of a spreadsheet's menu; move, duplicate and align one level down */
                static const struct { const char *label; int act; } add[] = {
                    {"Add row above", EX_TBL_ROW_ABOVE}, {"Add row below", EX_TBL_ROW_BELOW}, {"Add column to the left", EX_TBL_COL_LEFT}, {"Add column to the right", EX_TBL_COL_RIGHT}};
                int first = 1;
                for (i = 0; i < sizeof add / sizeof add[0]; i++)
                    if (ex_editor_table_can(e, (ExTableCmd)add[i].act)) { ITEM(add[i].label, EX_ICON_NONE, M_TBL + add[i].act, first); first = 0; }
                { PopupItem it_ = {"Row", EX_ICON_NONE, M_TBL_SUB_ROW, 0, 1, 1, NULL}; items[n++] = it_; }
                { PopupItem it_ = {"Column", EX_ICON_NONE, M_TBL_SUB_COL, 0, 0, 1, NULL}; items[n++] = it_; }
                if (ex_editor_table_can(e, EX_TBL_DEL_ROW)) ITEM_DANGER("Delete row", EX_ICON_TRASH, M_TBL + EX_TBL_DEL_ROW, 1);
                if (ex_editor_table_can(e, EX_TBL_DEL_COL)) ITEM_DANGER("Delete column", EX_ICON_TRASH, M_TBL + EX_TBL_DEL_COL, !ex_editor_table_can(e, EX_TBL_DEL_ROW));
            } else ITEM("Insert table", EX_ICON_NONE, M_TBL_INSERT, 1);
            { PopupItem it_ = {"Format", EX_ICON_NONE, M_FMT_SUB, 0, 0, 1, NULL}; items[n++] = it_; }     /* bold, italic... one level down (ISSUES 100) */
        }
    } else return 0;
#undef ITEM
#undef ITEM_DANGER
    g.x = x; g.y = y;
    dialog_popup(p, x, y, items, n, menu_done, NULL);
    return 1;
}
