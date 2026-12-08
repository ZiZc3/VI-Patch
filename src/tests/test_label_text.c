/* Host test for label_text.h (issue #205).
 *   cc -Wall -Wextra -Werror -O2 -Isrc src/tests/test_label_text.c -o /tmp/test_label_text
 * The strings are the exact bytes rc_rd() reads from the game's text object. */
#include "label_text.h"
#include <stdio.h>

static int failures;

static void check(const char *name, const char *s, size_t n, int want) {
    int got = label_text_is_custom(s, n);
    printf("%-42s -> %-11s (want %s)\n", name, got ? "ours" : "left alone",
           want ? "ours" : "left alone");
    if (got != want) failures++;
}

int main(void) {
    static const char en[] = "Thrillbilly Mud Club Radio";
    static const char en_ours[] = "Custom\0illy Mud Club Radio";
    static const char pt_ours[] = "Custom\0Clube de Lama Caipi";   /* issue #205 log */
    static const char other[] = "Clube de Lama Caipi";

    check("English, original", en, sizeof en, 1);
    check("English, after our in-place write", en_ours, sizeof en_ours, 1);
    check("Portuguese, after our in-place write", pt_ours, sizeof pt_ours, 1);
    check("another station's name", other, sizeof other, 0);
    check("Customized (no NUL after Custom)", "Customized", 11, 0);
    check("Custom without a terminator", "Custom", 6, 0);
    check("English name, one byte short", en, sizeof en - 2, 0);

    if (failures) {
        printf("%d case(s) failed\n", failures);
        return 1;
    }
    printf("all label cases pass\n");
    return 0;
}
