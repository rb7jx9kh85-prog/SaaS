/* FM band arithmetic (pure C, testable on the build host). Frequencies in kHz. */
#ifndef FM_BAND_H
#define FM_BAND_H
#include <stddef.h>

#define FM_BAND_MIN_KHZ 87500
#define FM_BAND_MAX_KHZ 108000
#define FM_STEP_KHZ     100

int    fm_clamp(int khz);
int    fm_snap(int khz);                       /* clamp + round to the 100 kHz grid */
int    fm_step(int khz, int steps, int wrap);  /* move by n steps, optional wrap-around */
void   fm_format(int khz, char *buf, size_t n);/* "101.1" */
int    fm_parse(const char *s);                /* "101.1" -> 101100, -1 on error */
double fm_fraction(int khz);                   /* 0.0 at 87.5 MHz, 1.0 at 108 MHz */
int    fm_from_fraction(double f);
int    fm_channel_count(void);                 /* 206 */
/* Click-wheel: converts an accumulated rotation (degrees) into steps and keeps the remainder. */
int    fm_wheel_steps(double *accumulated_degrees, double degrees_per_step);

#endif
