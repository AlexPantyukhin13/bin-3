/******************************************************************************
 * File: gamma_correction.h
 * Description: Perceptual brightness lookup table.
 *
 * gamma_correction_values[i] maps a linear brightness index i (0..250) to a
 * gamma-corrected PWM duty (0..250) so that equal index steps look like
 * equal brightness steps to the eye. 251 entries; output feeds
 * Nixie_*_PWM_set_duty() (NIXIE_ARR must be >= 250 minus clamping).
 ******************************************************************************/

#ifndef GAMMA_CORRECTION_H
#define GAMMA_CORRECTION_H

#include "ch32v00x.h"

extern const uint8_t gamma_correction_values[];

#endif // GAMMA_CORRECTION_H
