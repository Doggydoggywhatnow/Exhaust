/* Suggestions for the properties of a note (W6e): the names of the properties the vault uses (with their types) and, for each, the values the notes give it. Built from the
 * index on the service thread (never on the interface thread) and handed over as one object; the questions below are answered from memory. A name or a value is
 * spelled as most notes spell it, and compared without regard to case. */
#ifndef EXHAUST_PROPSUGGEST_H
#define EXHAUST_PROPSUGGEST_H
#include <stddef.h>

#include "exhaust_index.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ExPropValue { char *text; long count; } ExPropValue;                  /* a value and the notes that give it (a list: each item) */
typedef struct ExPropName { char *name; int type; long notes; ExPropValue *values; size_t nvalues; } ExPropName;
typedef struct ExPropSuggest { ExPropName *names; size_t n; } ExPropSuggest;

/* Reads the index: every property name with its type (the vault's, from types.ini under vault_root, else the most common) and the notes that have it; for a text, a list or
 * links property the values of the notes, a list's items one by one (the tags of the property `tags` or `tag` also give the tags written in the text of the notes), most used
 * first, up to 60 for a name, and only those that more than one note gives unless the name has few values (12 or fewer): a title that is different in every note is no help. */
ExPropSuggest *ex_propsuggest_load(ExIndex *r, const char *vault_root);
void ex_propsuggest_free(ExPropSuggest *s);

typedef struct ExPropHit { char label[160]; int type; long count; } ExPropHit;
/* The names that contain `query` (all of them for an empty query), those that start with it first, then by the notes that have them; not those in `skip`. Returns how many. */
size_t ex_propsuggest_names(const ExPropSuggest *s, const char *query, const char *const *skip, size_t nskip, ExPropHit *out, size_t max);
/* The values of the property `name` that contain `query`, as above by use; not those in `skip` (the items a list has already). */
size_t ex_propsuggest_values(const ExPropSuggest *s, const char *name, const char *query, const char *const *skip, size_t nskip, ExPropHit *out, size_t max);
/* A value just written in a note (ISSUES 114 a): offered at once, before the index has read the note and the next snapshot replaces this one. A list's items come
 * one a line; each is added to the name's values (the name too, with `type`, when the vault did not use it yet) unless it is there already. 0, or -1 when out of memory. */
int ex_propsuggest_learn(ExPropSuggest *s, const char *name, int type, const char *value);
/* The type of a name the vault uses, or -1. */
int ex_propsuggest_type(const ExPropSuggest *s, const char *name);

#ifdef __cplusplus
}
#endif
#endif
