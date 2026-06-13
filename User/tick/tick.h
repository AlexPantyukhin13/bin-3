/******************************************************************************
 * File: tick.h
 * Description: TIM2-based 1 ms tick counter for non-blocking timing.
 *
 * SysTick is not used because Delay_Init() configures it for the WCH SDK's
 * internal Delay_Ms()/Delay_Us(). TIM1 is taken by nixie PWM. TIM2 is free.
 ******************************************************************************/

#ifndef __TICK_H
#define __TICK_H

#include <stdint.h>

extern volatile uint32_t g_tick_ms;

/* Configure TIM2 for 1 ms update interrupts and enable it. */
void Tick_Init(void);

/* IRQ-safe read of the current millisecond counter. */
uint32_t Tick_Get(void);

#endif /* __TICK_H */
