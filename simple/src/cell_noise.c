#include "cell_noise.h"

#include <stddef.h>

uint32_t cn_isqrt32(uint32_t x)
{
    uint32_t res = 0u;
    uint32_t bit = 1uL << 30;

    while (bit > x) {
        bit >>= 2;
    }
    while (bit != 0u) {
        if (x >= res + bit) {
            x -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

void cn_init(cn_state_t *s, const cn_limits_t *limits)
{
    uint32_t i;

    if (s == NULL) {
        return;
    }
    for (i = 0u; i < CN_WINDOW; i++) {
        s->buf[i] = 0u;
    }
    s->head = 0u;
    s->count = 0u;
    if (limits != NULL) {
        s->limits = *limits;
    } else {
        s->limits.min_mv = CN_DEFAULT_MIN_MV;
        s->limits.max_mv = CN_DEFAULT_MAX_MV;
        s->limits.spike_mv = CN_DEFAULT_SPIKE_MV;
        s->limits.noise_rms_mv = CN_DEFAULT_NOISE_RMS_MV;
    }
}

void cn_push(cn_state_t *s, uint16_t sample_mv)
{
    if (s == NULL) {
        return;
    }
    s->buf[s->head] = sample_mv;
    s->head = (uint8_t)((s->head + 1u) % CN_WINDOW);
    if (s->count < CN_WINDOW) {
        s->count++;
    }
}

int cn_ready(const cn_state_t *s)
{
    return (s != NULL) && (s->count == CN_WINDOW);
}

cn_class_t cn_evaluate(const cn_state_t *s, cn_stats_t *out)
{
    uint32_t i;
    uint32_t sum = 0u;
    uint32_t mean;
    uint64_t sq_sum64 = 0u; /* 32 * 65535^2 does not fit in 32 bit */
    uint32_t var;
    uint16_t lo = 0xFFFFu;
    uint16_t hi = 0u;
    uint32_t max_dev = 0u;
    int out_of_range = 0;
    cn_stats_t st;

    if (!cn_ready(s)) {
        return CN_NOT_READY;
    }

    for (i = 0u; i < CN_WINDOW; i++) {
        uint16_t v = s->buf[i];
        sum += v;
        if (v < lo) { lo = v; }
        if (v > hi) { hi = v; }
        if ((v < s->limits.min_mv) || (v > s->limits.max_mv)) {
            out_of_range = 1;
        }
    }
    mean = sum / CN_WINDOW;   /* CN_WINDOW is a power of two -> shift */

    for (i = 0u; i < CN_WINDOW; i++) {
        uint32_t v = s->buf[i];
        uint32_t d = (v > mean) ? (v - mean) : (mean - v);
        sq_sum64 += (uint64_t)d * d;
        if (d > max_dev) { max_dev = d; }
    }
    var = (uint32_t)(sq_sum64 / CN_WINDOW);   /* d <= 65535 -> var < 2^32 */

    st.mean_mv = (uint16_t)mean;
    st.rms_mv = (uint16_t)cn_isqrt32(var);
    st.p2p_mv = (uint16_t)(hi - lo);
    st.max_dev_mv = (uint16_t)max_dev;
    if (out != NULL) {
        *out = st;
    }

    if (out_of_range) {
        return CN_OPEN_WIRE;
    }
    if (st.max_dev_mv > s->limits.spike_mv) {
        return CN_SPIKE;
    }
    if (st.rms_mv > s->limits.noise_rms_mv) {
        return CN_NOISY;
    }
    return CN_OK;
}

const char *cn_class_name(cn_class_t c)
{
    switch (c) {
    case CN_OK:        return "OK";
    case CN_NOISY:     return "NOISY";
    case CN_SPIKE:     return "SPIKE";
    case CN_OPEN_WIRE: return "OPEN_WIRE";
    case CN_NOT_READY: return "NOT_READY";
    default:           return "UNKNOWN";
    }
}
