/* Writing links the way the settings ask (W8, docs/formats.md *Links the way you ask (W8)*): the text of a link to a file, in the form `use_wikilinks` and
 * `link_format` choose, and the rules that find a file from a link's text, kept in memory over a list of the vault's paths. Pure functions of that list, so
 * they run on the interface thread (a click, the `[[` list) and on the service thread (the index's paths) and are tested against the index's own resolver. */
#ifndef EXHAUST_LINKWRITE_H
#define EXHAUST_LINKWRITE_H

#include <stddef.h>

#include "exhaust_index.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ExLinkFormat { EX_LINKFMT_SHORTEST, EX_LINKFMT_RELATIVE, EX_LINKFMT_ABSOLUTE } ExLinkFormat;
ExLinkFormat ex_linkfmt_parse(const char *setting);          /* "shortest", "relative" or "absolute"; anything else is shortest */

/* Every file of the vault, as paths from the vault with `/` separators. The list is not copied: the strings must outlive the calls. */
typedef struct ExLinkFiles { const char *const *paths; size_t n; } ExLinkFiles;

/* Percent-encodes a Markdown link destination: a blank, `%`, `(`, `)`, `<`, `>`, `#`, `?` and control characters; bytes above 0x7f too when encode_non_ascii. malloc'ed. */
char *ex_link_url_encode(const char *s, int encode_non_ascii);

/* Finds the file a link's text names, by the rules of *Links resolve* (docs/formats.md) without aliases: `target` is what is written before `#` and `|`
 * (for a Markdown link decoded, `md` = 1). `from` is the note that holds the link ("" for none). Writes the path to out and returns 1, or returns 0. */
int ex_linkfmt_resolve(const ExLinkFiles *files, const char *from, const char *target, int md, char *out, size_t cap);

/* The text that names `to` in a link written in the note `from`: for a wikilink (md = 0) a note without `.md`; for a Markdown link (md = 1) the path as written, with
 * `.md`, not yet percent-encoded. The text is checked with ex_linkfmt_resolve and is the path from the vault when anything else would be found. malloc'ed. */
char *ex_linkfmt_target(const ExLinkFiles *files, ExLinkFormat fmt, const char *from, const char *to, int md);

/* A whole link to `to`: `[[T#sub|alias]]` or `![[T]]` with wikilinks, `[text](dest#sub)` or `![alias](dest)` without. `sub` is "" or `#Heading` or `#^block`; `alias` may be NULL. malloc'ed. */
char *ex_linkfmt_link(const ExLinkFiles *files, ExLinkFormat fmt, int wikilinks, const char *from, const char *to, const char *sub, const char *alias, int embed);

/* The paths of the index's `files` table, for the service thread: *out is filled (the strings and the array are malloc'ed), free it with ex_linkfiles_free. 0 on success. */
int ex_linkfiles_load(ExIndex *r, ExLinkFiles *out);
void ex_linkfiles_free(ExLinkFiles *f);

#ifdef __cplusplus
}
#endif
#endif
