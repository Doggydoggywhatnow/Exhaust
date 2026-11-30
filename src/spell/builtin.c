#include <string.h>

#include "exhaust_spell.h"

extern const unsigned char ex_dict_en_us_aff[], ex_dict_en_us_dic[];
extern const unsigned long ex_dict_en_us_aff_len, ex_dict_en_us_dic_len;

/* Words of note-taking that the SCOWL list lacks, and their plurals (W3): flagging "callout" in a note about callouts was the first thing
 * a writer saw. They are stems of the built-in dictionary, so they are also offered as suggestions. */
static const char *const extra_words[] = { "callout", "callouts", "backlink", "backlinks", "wikilink", "wikilinks", "frontmatter", 0 };

ExSpell *ex_spell_create_en_us(void) {
    ExSpell *s = ex_spell_create((const char *)ex_dict_en_us_aff, ex_dict_en_us_aff_len, (const char *)ex_dict_en_us_dic, ex_dict_en_us_dic_len, 0, 0);
    size_t i;
    if (s) for (i = 0; extra_words[i]; i++) ex_spell_add_word(s, extra_words[i], strlen(extra_words[i]));
    return s;
}
