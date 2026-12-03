/*
 * SIL runner: feeds generated windows (stdin) through the unmodified
 * firmware module and compares the result with the expected class.
 */
#include <stdio.h>
#include <string.h>
#include "cell_noise.h"

#define N_CLASSES 4

static const char *const names[N_CLASSES] = { "OK", "NOISY", "SPIKE", "OPEN_WIRE" };

static int class_index(const char *name)
{
    int i;
    for (i = 0; i < N_CLASSES; i++) {
        if (strcmp(name, names[i]) == 0) { return i; }
    }
    return -1;
}

int main(void)
{
    char expected[16];
    int detected[N_CLASSES] = { 0 };
    int correct[N_CLASSES] = { 0 };
    int total = 0;
    int ok = 0;
    int line = 0;

    while (scanf("%15s", expected) == 1) {
        cn_state_t s;
        cn_class_t got;
        unsigned v;
        unsigned i;
        int exp_idx = class_index(expected);

        line++;
        cn_init(&s, NULL);
        for (i = 0u; i < CN_WINDOW; i++) {
            if (scanf("%u", &v) != 1 || v > 65535u) {
                fprintf(stderr, "bad input on window %d\n", line);
                return 2;
            }
            cn_push(&s, (uint16_t)v);
        }
        if (exp_idx < 0) {
            fprintf(stderr, "unknown class '%s' on window %d\n", expected, line);
            return 2;
        }
        got = cn_evaluate(&s, NULL);
        total++;
        if ((int)got >= 0 && (int)got < N_CLASSES) {
            detected[got]++;
        }
        if ((int)got == exp_idx) {
            ok++;
            correct[got]++;
        } else {
            printf("MISMATCH window %3d: expected %-9s got %s\n",
                   line, expected, cn_class_name(got));
        }
    }

    printf("SIL result: %d/%d windows classified as expected\n", ok, total);
    for (line = 0; line < N_CLASSES; line++) {
        printf("  %-9s detected %3d, correct %3d\n",
               names[line], detected[line], correct[line]);
    }
    return (total > 0 && ok == total) ? 0 : 1;
}
