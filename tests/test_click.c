/* click_count (ISSUES 127): a press is the next of a double or triple click only if it is quick, of the same button in the same window and near the last press. The main loop used to
 * count by time alone, so two quick clicks in different places selected a word, and typing then replaced it. */
#include <stdio.h>
#include <string.h>

#include "exhaust_input.h"

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

int main(void) {
    ExClickTracker t;
    memset(&t, 0, sizeof t);
    CHECK(ex_click_next(&t, 1000, 100, 100, 1, 7, 5) == 1);
    CHECK(ex_click_next(&t, 1100, 102, 99, 1, 7, 5) == 2);              /* quick and near: a double click */
    CHECK(ex_click_next(&t, 1200, 100, 100, 1, 7, 5) == 3);             /* and a triple */
    CHECK(ex_click_next(&t, 1300, 100, 200, 1, 7, 5) == 1);             /* quick but 100 px away: a new series (the bug) */
    CHECK(ex_click_next(&t, 1400, 100, 200, 1, 7, 5) == 2);             /* the series goes on from the new place */
    CHECK(ex_click_next(&t, 1900, 100, 200, 1, 7, 5) == 1);             /* more than 400 ms later */
    CHECK(ex_click_next(&t, 2000, 100, 200, 3, 7, 5) == 1);             /* another button */
    CHECK(ex_click_next(&t, 2100, 100, 200, 3, 8, 5) == 1);             /* another window */
    CHECK(ex_click_next(&t, 2200, 100, 200, 3, 8, 5) == 2);
    CHECK(ex_click_next(&t, 2300, 105, 200, 3, 8, 5) == 3);            /* exactly the slop away still counts */
    CHECK(ex_click_next(&t, 2400, 111, 200, 3, 8, 5) == 1);            /* just beyond it from the last press does not */
    CHECK(ex_click_next(&t, 2500, 111, 200, 3, 8, 5) == 2);
    if (failures) { fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    printf("click_count: ok\n");
    return 0;
}
