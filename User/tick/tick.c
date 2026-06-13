/******************************************************************************
 * File: tick.c
 * Description: TIM2-based 1 ms tick counter (see tick.h).
 ******************************************************************************/

#include "tick.h"
#include "ch32v00x.h"
#include "irq_critical.h"

volatile uint32_t g_tick_ms = 0;

void TIM2_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void TIM2_IRQHandler(void)
{
    if(TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET)
    {
        g_tick_ms++;
        TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
    }
}

void Tick_Init(void)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    /* 1 uss per timer tick, update every 1000 ticks = 1 ms */
    TIM_TimeBaseInitStructure.TIM_Prescaler     = (uint16_t)(SystemCoreClock / 1000000UL - 1UL);
    TIM_TimeBaseInitStructure.TIM_Period        = 999;
    TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInitStructure.TIM_CounterMode   = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseInitStructure);

    TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
    TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);

    NVIC_InitStructure.NVIC_IRQChannel = TIM2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    TIM_Cmd(TIM2, ENABLE);
}

uint32_t Tick_Get(void)
{
    uint32_t t;

    uint32_t irq_state = enter_critical();
    t = g_tick_ms;
    exit_critical(irq_state);

    return t;
}
