/* Unit tests for cell_noise (simple variant). No framework, plain C99. */
#include <stdio.h>
#include "cell_noise.h"

static int checks = 0;
static int failures = 0;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static void fill(cn_state_t *s, uint16_t v)
{
    uint32_t i;
    for (i = 0u; i < CN_WINDOW; i++) { cn_push(s, v); }
}

static void test_isqrt(void)
{
    CHECK(cn_isqrt32(0u) == 0u);
    CHECK(cn_isqrt32(1u) == 1u);
    CHECK(cn_isqrt32(99u) == 9u);
    CHECK(cn_isqrt32(100u) == 10u);
    CHECK(cn_isqrt32(0xFFFFFFFFu) == 65535u);
}

static void test_ring_buffer(void)
{
    cn_state_t s;
    uint32_t i;

    cn_init(&s, NULL);
    CHECK(!cn_ready(&s));
    CHECK(cn_evaluate(&s, NULL) == CN_NOT_READY);
    for (i = 0u; i < CN_WINDOW - 1u; i++) { cn_push(&s, 3700u); }
    CHECK(!cn_ready(&s));
    cn_push(&s, 3700u);
    CHECK(cn_ready(&s));
    CHECK(s.head == 0u);
    /* overflow: older samples are overwritten, count stays at the window size */
    for (i = 0u; i < 10u; i++) { cn_push(&s, 3800u); }
    CHECK(s.count == CN_WINDOW);
    CHECK(s.head == 10u);
    /* push a full window of a new value: old values are gone */
    fill(&s, 3600u);
    {
        cn_stats_t st;
        CHECK(cn_evaluate(&s, &st) == CN_OK);
        CHECK(st.mean_mv == 3600u);
    }
}

static void test_null_safety(void)
{
    cn_stats_t st;
    cn_init(NULL, NULL);
    cn_push(NULL, 3700u);
    CHECK(cn_ready(NULL) == 0);
    CHECK(cn_evaluate(NULL, &st) == CN_NOT_READY);
    CHECK(cn_evaluate(NULL, NULL) == CN_NOT_READY);
}

static void test_constant_signal(void)
{
    cn_state_t s;
    cn_stats_t st;
    cn_init(&s, NULL);
    fill(&s, 3700u);
    CHECK(cn_evaluate(&s, &st) == CN_OK);
    CHECK(st.mean_mv == 3700u);
    CHECK(st.rms_mv == 0u);
    CHECK(st.p2p_mv == 0u);
    CHECK(st.max_dev_mv == 0u);
}

static void test_square_wave_10mv_rms(void)
{
    /* alternating 3690 / 3710: mean 3700, every deviation 10 -> RMS exactly 10 */
    cn_state_t s;
    cn_stats_t st;
    uint32_t i;
    cn_init(&s, NULL);
    for (i = 0u; i < CN_WINDOW; i++) { cn_push(&s, (i & 1u) ? 3710u : 3690u); }
    CHECK(cn_evaluate(&s, &st) == CN_NOISY);
    CHECK(st.mean_mv == 3700u);
    CHECK(st.rms_mv == 10u);
    CHECK(st.p2p_mv == 20u);
    CHECK(st.max_dev_mv == 10u);
}

static void test_largest_input_no_overflow(void)
{
    cn_state_t s;
    cn_stats_t st;
    uint32_t i;
    cn_limits_t wide = { 0u, 65535u, 65535u, 65535u };

    cn_init(&s, &wide);
    fill(&s, 65535u);
    CHECK(cn_evaluate(&s, &st) == CN_OK);
    CHECK(st.mean_mv == 65535u);
    CHECK(st.rms_mv == 0u);

    /* half 0, half 65535: deviation ~32767 everywhere, sum of squares > 2^32 */
    cn_init(&s, &wide);
    for (i = 0u; i < CN_WINDOW; i++) { cn_push(&s, (i & 1u) ? 65535u : 0u); }
    CHECK(cn_evaluate(&s, &st) == CN_OK);
    CHECK(st.mean_mv == 32767u);
    CHECK(st.rms_mv == 32767u);
    CHECK(st.p2p_mv == 65535u);
}

static cn_class_t one_sample(uint16_t base, uint16_t odd)
{
    cn_state_t s;
    uint32_t i;
    cn_init(&s, NULL);
    for (i = 0u; i < CN_WINDOW - 1u; i++) { cn_push(&s, base); }
    cn_push(&s, odd);
    return cn_evaluate(&s, NULL);
}

static void test_range_boundaries(void)
{
    cn_state_t s;
    cn_init(&s, NULL);
    fill(&s, 2500u);
    CHECK(cn_evaluate(&s, NULL) == CN_OK);          /* exactly min is valid */
    fill(&s, 2499u);
    CHECK(cn_evaluate(&s, NULL) == CN_OPEN_WIRE);
    fill(&s, 4250u);
    CHECK(cn_evaluate(&s, NULL) == CN_OK);          /* exactly max is valid */
    fill(&s, 4251u);
    CHECK(cn_evaluate(&s, NULL) == CN_OPEN_WIRE);
    CHECK(one_sample(3700u, 0u) == CN_OPEN_WIRE);   /* one dead sample is enough */
}

static void test_spike_boundary(void)
{
    /* 31 x 3700 and one odd sample: mean = 3701 for both cases below */
    cn_state_t s;
    cn_stats_t st;
    uint32_t i;

    cn_init(&s, NULL);
    for (i = 0u; i < CN_WINDOW - 1u; i++) { cn_push(&s, 3700u); }
    cn_push(&s, 3741u);                              /* deviation exactly 40 */
    CHECK(cn_evaluate(&s, &st) != CN_SPIKE);         /* (RMS 7 -> NOISY) */
    CHECK(st.max_dev_mv == 40u);

    CHECK(one_sample(3700u, 3742u) == CN_SPIKE);     /* deviation 41 */
}

static void test_noise_boundary(void)
{
    cn_state_t s;
    cn_stats_t st;
    uint32_t i;

    /* square wave +-5 -> RMS exactly 5 -> not above the limit */
    cn_init(&s, NULL);
    for (i = 0u; i < CN_WINDOW; i++) { cn_push(&s, (i & 1u) ? 3705u : 3695u); }
    CHECK(cn_evaluate(&s, &st) == CN_OK);
    CHECK(st.rms_mv == 5u);

    /* square wave +-6 -> RMS 6 -> NOISY */
    cn_init(&s, NULL);
    for (i = 0u; i < CN_WINDOW; i++) { cn_push(&s, (i & 1u) ? 3706u : 3694u); }
    CHECK(cn_evaluate(&s, &st) == CN_NOISY);
}

static void test_priority(void)
{
    /* out-of-range value is also a spike: OPEN_WIRE wins */
    CHECK(one_sample(3700u, 4300u) == CN_OPEN_WIRE);
}

static void test_custom_limits_and_names(void)
{
    cn_state_t s;
    cn_limits_t tight = { 3000u, 4000u, 5u, 1u };
    cn_init(&s, &tight);
    fill(&s, 3500u);
    cn_push(&s, 3510u);
    CHECK(cn_evaluate(&s, NULL) == CN_SPIKE);
    CHECK(cn_class_name(CN_OPEN_WIRE)[0] == 'O');
    CHECK(cn_class_name((cn_class_t)99)[0] == 'U');
}

int main(void)
{
    test_isqrt();
    test_ring_buffer();
    test_null_safety();
    test_constant_signal();
    test_square_wave_10mv_rms();
    test_largest_input_no_overflow();
    test_range_boundaries();
    test_spike_boundary();
    test_noise_boundary();
    test_priority();
    test_custom_limits_and_names();

    printf("Unit tests: %d/%d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
