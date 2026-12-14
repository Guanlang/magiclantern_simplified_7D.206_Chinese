/* Focus peaking controls and LiveView dot filtering. GPL v2 or later. */
#ifndef ML_FOCUS_PEAKING_H
#define ML_FOCUS_PEAKING_H

#include <stdint.h>

/* One click in tenths of a percent: 0.1, ..., 0.9, 1.0, 1.5, ..., 5.0. */
static inline int peaking_density_click(int value, int delta)
{
    if (delta < 0)
    {
        if (value <= 1) return 50;
        return value <= 10 ? value - 1 : (value - 1) / 5 * 5;
    }
    if (value >= 50) return 1;
    return value < 10 ? value + 1 : (value / 5 + 1) * 5;
}

/* Use only the eight surrounding luma samples in a 3x3 UYVY window.
 * Discard each extreme so an isolated bright or dark pixel cannot
 * support a dot at its own position or at an adjacent position.
 * Called only for candidates that pass the ordinary Laplacian test. */
static inline int peaking_has_detail(const uint8_t *p, int pitch, int contrast)
{
    const uint8_t *top = p - pitch;
    const uint8_t *bottom = p + pitch;
    const uint8_t ring[8] = {
        top[-2], top[0], top[2], p[-2], p[2],
        bottom[-2], bottom[0], bottom[2]
    };
    int low = 255, low2 = 255, high = 0, high2 = 0;
    for (int i = 0; i < 8; i++)
    {
        int v = ring[i];
        if (v < low2)
        {
            low2 = v < low ? low : v;
            if (v < low) low = v;
        }
        if (v > high2)
        {
            high2 = v > high ? high : v;
            if (v > high) high = v;
        }
    }
    return high2 - low2 >= contrast;
}

struct peaking_state
{
    int threshold;
    int step;
};

/* Count candidates before filtering so rejected noise does not lower
 * the threshold. Hold within 1/8 of the requested density. If a single
 * threshold increment would skip the entire band, keep the tied edges. */
static inline int peaking_update(struct peaking_state *state, int total,
                                int hits, int stronger, int per_mille)
{
    if (total <= 0) return 0;
    int target = (total * per_mille + 500) / 1000;
    int margin = target / 8;
    int step = 0;
    if (hits > target + margin && stronger >= target - margin)
    {
        step = state->step > 0 ? state->step + 1 : 1;
        if (step > 5) step = 5;
    }
    else if (hits < target - margin)
    {
        step = state->step < 0 ? state->step - 1 : -1;
        if (step < -5) step = -5;
    }
    int next = state->threshold + step;
    if (next > 255) next = 255;
    if (next < 15) next = 15;
    state->step = next - state->threshold;
    state->threshold = next;
    return state->step;
}

#endif
