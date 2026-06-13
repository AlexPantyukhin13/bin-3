/******************************************************************************
 * File: nixie_pwm.h
 * Description: TIM1-based PWM driver for the two nixie dot channels.
 *              Left dot  = PC3 / TIM1_CH3, right dot = PD2 / TIM1_CH1.
 *
 * Resolution: NIXIE_LEVELS steps (duty 0..NIXIE_ARR) at NIXIE_FREQ_HZ.
 * NIXIE_LEVELS must stay in sync with gamma_correction_values[], whose
 * entries span 0..250 — i.e. 251 levels (duty NIXIE_ARR = fully on).
 ******************************************************************************/

#ifndef NIXIE_PWM_H
#define NIXIE_PWM_H

#define NIXIE_LEVELS        250U
#define NIXIE_FREQ_HZ       2000U
#define NIXIE_TIMER_CLK_HZ  SystemCoreClock

#define NIXIE_ARR           (NIXIE_LEVELS - 1U)                               // 249
#define NIXIE_PSC           ((NIXIE_TIMER_CLK_HZ/(NIXIE_FREQ_HZ*NIXIE_LEVELS)) - 1U) // 95 @ 48 MHz

#include "ch32v00x.h"
#include "gamma_correction.h"

/* Initialise GPIO (PC3, PD2) and TIM1 PWM on both channels, duty 0. */
void Nixie_PWM_Init(void);

/* Set duty for one channel. value is clamped to NIXIE_ARR. */
void Nixie_Left_PWM_set_duty(uint16_t value);
void Nixie_Right_PWM_set_duty(uint16_t value);

#endif // NIXIE_PWM_H
