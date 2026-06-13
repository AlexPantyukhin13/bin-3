/******************************************************************************
 * File: nixie_control.h
 * Description: Nixie dot state machine — OFF / static brightness / breathe
 ******************************************************************************/

#ifndef NIXIE_CONTROL_H
#define NIXIE_CONTROL_H

#include <stdint.h>

/******************************************************************************
 * Types
 ******************************************************************************/

typedef enum {
    NIXIE_LEFT  = 0,
    NIXIE_RIGHT = 1,
} NixieChannel_t;

typedef enum {
    NIXIE_MODE_OFF     = 0,
    NIXIE_MODE_STATIC,      // fixed brightness (ON or PWM)
    NIXIE_MODE_BREATHE,
} NixieMode_t;

/******************************************************************************
 * API
 ******************************************************************************/

/* Call once before the main loop. Initialises PWM hardware and sets both
   dots to OFF. */
void Nixie_Control_Init(void);

/* Call every main loop iteration. tick_ms is the current millisecond counter
   (from TIM2 tick module). Advances the breathe animation when due. */
void Nixie_Control_Update(uint32_t tick_ms);

/* Turn a dot off and exit breathe mode. */
void Nixie_Set_Off(NixieChannel_t ch);

/* Turn a dot on at full brightness and exit breathe mode. */
void Nixie_Set_On(NixieChannel_t ch);

/* Set a dot to a fixed brightness (1–100 %) and exit breathe mode.
   Values outside 1–100 are clamped. Gamma correction is applied. */
void Nixie_Set_PWM(NixieChannel_t ch, uint8_t percent);

/* Start breathe animation on a dot.
   Animation always restarts from 0 (dark) and ramps up. */
void Nixie_Set_Breathe(NixieChannel_t ch);

/* Set global breathe speed (1 = slowest, 10 = fastest).
   Takes effect on the next animation step. Default: 5. */
void Nixie_Set_Breathe_Speed(uint8_t speed);

#endif /* NIXIE_CONTROL_H */
