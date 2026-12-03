# Simple variant – cell noise classifier in one module

A deliberately small version of the classifier for quick reading: one C module,
plain unit tests and a software-in-the-loop (SIL) run. The full project with
more classes, pytest SIL, back-to-back tests, Cortex-M4/QEMU and internal
resistance / SoH lives in the repository root.

## What it does

`src/cell_noise.c` keeps the last 32 cell voltage samples (mV) in a ring buffer,
computes mean, RMS noise (standard deviation), peak-to-peak and the largest
deviation from the mean, and classifies the window:

| Class | Rule (default Li-ion limits) |
|-------|------------------------------|
| `OPEN_WIRE` | any sample outside 2500–4250 mV (broken sense line / sensor fault) |
| `SPIKE` | one sample deviates more than 40 mV from the mean |
| `NOISY` | RMS noise above 5 mV |
| `OK` | everything else |

Priority is top to bottom. Embedded rules: C99, no dynamic memory, no floating
point (integer square root), fixed-size buffers, NULL-safe API, builds clean with
`-Wall -Wextra -Werror -pedantic`.

```c
cn_state_t s;
cn_stats_t st;
cn_init(&s, NULL);                 /* NULL -> default limits */
cn_push(&s, sample_mv);            /* once per measurement   */
if (cn_ready(&s)) {
    cn_class_t c = cn_evaluate(&s, &st);
}
```

## Tests

```
make test   # unit tests
make sil    # SIL: 100 generated windows through the unmodified module
make        # both
```

* **Unit tests** (`tests/test_cell_noise.c`, 49 checks): integer square root,
  ring-buffer wrap-around, NULL safety, known signals (constant, square wave with
  exactly 10 mV RMS), largest input without overflow, and every limit at its
  boundary value.
* **SIL** (`sil/gen_signals.py` + `sil/sil_runner.c`): 100 windows with a fixed
  seed – clean, charge ripple, noisy, spike, open wire.

```
SIL result: 100/100 windows classified as expected
  OK        detected  40, correct  40
  NOISY     detected  20, correct  20
  SPIKE     detected  20, correct  20
  OPEN_WIRE detected  20, correct  20
```

Note on test data: a spike pushed above 4250 mV is an out-of-range value, and by
the spec `OPEN_WIRE` is then the correct class. The generator therefore keeps
`base + spike` inside the valid range.

## Limitations

Learning / portfolio code, not run on real hardware. Thresholds are example
values, not taken from a specific AFE datasheet.
