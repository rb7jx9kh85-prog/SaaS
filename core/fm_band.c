#include "fm_band.h"
#include <stdio.h>
#include <stdlib.h>

int fm_clamp(int khz) {
    if (khz < FM_BAND_MIN_KHZ) return FM_BAND_MIN_KHZ;
    if (khz > FM_BAND_MAX_KHZ) return FM_BAND_MAX_KHZ;
    return khz;
}

int fm_snap(int khz) {
    int off = fm_clamp(khz) - FM_BAND_MIN_KHZ;
    int n = (off + FM_STEP_KHZ / 2) / FM_STEP_KHZ;
    return fm_clamp(FM_BAND_MIN_KHZ + n * FM_STEP_KHZ);
}

int fm_channel_count(void) {
    return (FM_BAND_MAX_KHZ - FM_BAND_MIN_KHZ) / FM_STEP_KHZ + 1;
}

int fm_step(int khz, int steps, int wrap) {
    int count = fm_channel_count();
    int idx = (fm_snap(khz) - FM_BAND_MIN_KHZ) / FM_STEP_KHZ + steps;
    if (wrap) {
        idx %= count;
        if (idx < 0) idx += count;
    } else {
        if (idx < 0) idx = 0;
        if (idx >= count) idx = count - 1;
    }
    return FM_BAND_MIN_KHZ + idx * FM_STEP_KHZ;
}

void fm_format(int khz, char *buf, size_t n) {
    khz = fm_snap(khz);
    snprintf(buf, n, "%d.%d", khz / 1000, (khz % 1000) / 100);
}

int fm_parse(const char *s) {
    char *end;
    double mhz;
    if (!s || !*s) return -1;
    mhz = strtod(s, &end);
    if (end == s || *end != '\0') return -1;
    if (mhz < 87.5 - 0.001 || mhz > 108.0 + 0.001) return -1;
    return fm_snap((int)(mhz * 1000.0 + 0.5));
}

double fm_fraction(int khz) {
    return (double)(fm_snap(khz) - FM_BAND_MIN_KHZ) / (double)(FM_BAND_MAX_KHZ - FM_BAND_MIN_KHZ);
}

int fm_from_fraction(double f) {
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    return fm_snap(FM_BAND_MIN_KHZ + (int)(f * (FM_BAND_MAX_KHZ - FM_BAND_MIN_KHZ) + 0.5));
}

int fm_wheel_steps(double *acc, double per_step) {
    int steps = 0;
    if (per_step <= 0) return 0;
    while (*acc >= per_step)  { *acc -= per_step; steps++; }
    while (*acc <= -per_step) { *acc += per_step; steps--; }
    return steps;
}
