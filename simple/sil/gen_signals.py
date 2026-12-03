#!/usr/bin/env python3
"""Generate simulated cell voltage windows for the SIL test.

Output (stdout), one window per line:
    <EXPECTED_CLASS> <s0> <s1> ... <s31>      (mV, integers)

100 windows with a fixed seed: 20 clean, 20 charge ripple (both expected OK),
20 noisy, 20 spike, 20 open wire.
"""
import math
import random
import sys

WINDOW = 32
MIN_MV, MAX_MV = 2500, 4250
SEED = 20261203


def clamp_valid(v):
    # keep every non-open-wire sample inside the valid range
    return max(MIN_MV, min(MAX_MV, int(round(v))))


def clean(rng):
    base = rng.uniform(3300, 4100)
    return [clamp_valid(base + rng.gauss(0, 1.0)) for _ in range(WINDOW)]


def charge_ripple(rng):
    base = rng.uniform(3300, 4100)
    amp = rng.uniform(2.0, 4.0)          # RMS of a sine = amp / sqrt(2) < 3 mV
    phase = rng.uniform(0, 2 * math.pi)
    return [clamp_valid(base + amp * math.sin(2 * math.pi * i / 8 + phase))
            for i in range(WINDOW)]


def noisy(rng):
    base = rng.uniform(3300, 4100)
    sigma = rng.uniform(9.0, 12.0)
    while True:
        w = [clamp_valid(base + rng.gauss(0, sigma)) for _ in range(WINDOW)]
        mean = sum(w) / WINDOW
        if max(abs(v - mean) for v in w) <= 35:   # noisy, but no single spike
            return w


def spike(rng):
    # base + 120 mV must stay <= MAX_MV, otherwise the spike is an
    # out-of-range value and OPEN_WIRE is the correct class per spec
    base = rng.uniform(3300, 4100)
    w = [clamp_valid(base + rng.gauss(0, 1.0)) for _ in range(WINDOW)]
    height = rng.uniform(60, 120)
    pos = rng.randrange(WINDOW)
    w[pos] = clamp_valid(w[pos] + rng.choice((-1, 1)) * height)
    return w


def open_wire(rng):
    w = clean(rng)
    n = rng.randint(1, 4)
    for pos in rng.sample(range(WINDOW), n):
        w[pos] = rng.choice((0, rng.randint(0, 2000), 65535, rng.randint(4400, 5000)))
    return w


def main():
    rng = random.Random(SEED)
    plan = [("OK", clean)] * 20 + [("OK", charge_ripple)] * 20 + \
           [("NOISY", noisy)] * 20 + [("SPIKE", spike)] * 20 + \
           [("OPEN_WIRE", open_wire)] * 20
    out = sys.stdout
    for expected, fn in plan:
        w = fn(rng)
        out.write(expected + " " + " ".join(str(v) for v in w) + "\n")


if __name__ == "__main__":
    main()
