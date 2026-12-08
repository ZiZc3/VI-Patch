/* Text of the hidden station's radio-wheel label. Kept apart from vipatch.c so the
 * match can be checked on a PC (tests/test_label_text.c).
 *
 * The game's text object for key 0xFD094486 holds "Thrillbilly Mud Club Radio" in
 * English. The payload's capture writes "Custom" into that string in place, and a
 * localized game leaves the rest of its own name after the terminator:
 * "Custom\0Clube de Lama Caipi" (Portuguese, issue #205). Only the prefix of our
 * own write is meaningful; the bytes after the NUL belong to the game. */
#ifndef LABEL_TEXT_H
#define LABEL_TEXT_H
#include <stddef.h>
#include <string.h>

static int label_text_is_custom(const char *cur, size_t n) {
    static const char en[] = "Thrillbilly Mud Club Radio";
    static const char ours[] = "Custom";
    if (n >= sizeof en - 1 && !memcmp(cur, en, sizeof en - 1)) return 1;
    if (n >= sizeof ours && !memcmp(cur, ours, sizeof ours)) return 1;
    return 0;
}

#endif
