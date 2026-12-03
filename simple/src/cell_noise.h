/*
 * cell_noise.h - minimal cell voltage noise classifier (simple variant)
 *
 * Collects the last CN_WINDOW cell voltage samples (mV) in a ring buffer,
 * computes mean, RMS noise (standard deviation), peak-to-peak and the
 * largest deviation from the mean, and classifies the window.
 *
 * Embedded rules: C99, no dynamic memory, no floating point,
 * fixed-size buffers, every API function is NULL-safe.
 */
#ifndef CELL_NOISE_SIMPLE_H
#define CELL_NOISE_SIMPLE_H

#include <stdint.h>

#define CN_WINDOW 32u

/* Default limits for a Li-ion cell */
#define CN_DEFAULT_MIN_MV        2500u
#define CN_DEFAULT_MAX_MV        4250u
#define CN_DEFAULT_SPIKE_MV        40u
#define CN_DEFAULT_NOISE_RMS_MV     5u

typedef enum {
    CN_OK = 0,
    CN_NOISY,
    CN_SPIKE,
    CN_OPEN_WIRE,
    CN_NOT_READY      /* fewer than CN_WINDOW samples so far, or bad argument */
} cn_class_t;

typedef struct {
    uint16_t min_mv;        /* below -> OPEN_WIRE */
    uint16_t max_mv;        /* above -> OPEN_WIRE */
    uint16_t spike_mv;      /* |sample - mean| above -> SPIKE */
    uint16_t noise_rms_mv;  /* RMS above -> NOISY */
} cn_limits_t;

typedef struct {
    uint16_t buf[CN_WINDOW];
    uint8_t  head;          /* next write position */
    uint8_t  count;         /* valid samples, saturates at CN_WINDOW */
    cn_limits_t limits;
} cn_state_t;

typedef struct {
    uint16_t mean_mv;
    uint16_t rms_mv;        /* standard deviation, rounded down */
    uint16_t p2p_mv;        /* max - min */
    uint16_t max_dev_mv;    /* largest |sample - mean| */
} cn_stats_t;

void        cn_init(cn_state_t *s, const cn_limits_t *limits); /* limits NULL -> defaults */
void        cn_push(cn_state_t *s, uint16_t sample_mv);
int         cn_ready(const cn_state_t *s);
cn_class_t  cn_evaluate(const cn_state_t *s, cn_stats_t *out); /* out may be NULL */
const char *cn_class_name(cn_class_t c);
uint32_t    cn_isqrt32(uint32_t x);

#endif /* CELL_NOISE_SIMPLE_H */
