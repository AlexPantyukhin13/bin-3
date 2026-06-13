#include "nixie_pwm.h"

static void Nixie_Left_PWM_GPIO_Init (void);

static void Nixie_Right_PWM_GPIO_Init (void);

// GPIO C3
static void Nixie_Left_PWM_GPIO_Init (void) {
    RCC_APB2PeriphClockCmd (RCC_APB2Periph_GPIOC, ENABLE);

    GPIO_InitTypeDef GPIO_InitStructure = {0};

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init (GPIOC, &GPIO_InitStructure);
}

// GPIO D2
static void Nixie_Right_PWM_GPIO_Init (void) {
    RCC_APB2PeriphClockCmd (RCC_APB2Periph_GPIOD, ENABLE);

    GPIO_InitTypeDef GPIO_InitStructure = {0};

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init (GPIOD, &GPIO_InitStructure);
}

void Nixie_PWM_Init (void) {
    // Init GPIO
    Nixie_Left_PWM_GPIO_Init();
    Nixie_Right_PWM_GPIO_Init();

    // Here we just initialize Timer 1 and all desired configurations
    TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure = {0};

    RCC_APB2PeriphClockCmd (RCC_APB2Periph_TIM1, ENABLE);
    TIM_TimeBaseInitStructure.TIM_Period = NIXIE_ARR;
    TIM_TimeBaseInitStructure.TIM_Prescaler = NIXIE_PSC;
    TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInitStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit (TIM1, &TIM_TimeBaseInitStructure);


    TIM_OCInitTypeDef TIM_OCInitStructure = {0};

    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;

    // TODO: Value should be settled outside cause it defines skvazhnost
    TIM_OCInitStructure.TIM_Pulse = 0;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;

    // Left OC3
    TIM_OC3Init (TIM1, &TIM_OCInitStructure);

    // Right OC1
    TIM_OC1Init (TIM1, &TIM_OCInitStructure);

    TIM_CtrlPWMOutputs (TIM1, ENABLE);

    // Left OC3
    TIM_OC3PreloadConfig (TIM1, TIM_OCPreload_Disable);

    // Right OC1
    TIM_OC1PreloadConfig (TIM1, TIM_OCPreload_Disable);

    TIM_ARRPreloadConfig (TIM1, ENABLE);
    TIM_Cmd (TIM1, ENABLE);
}

// Timer 1 Channel 3 (left dot, PC3). Duty clamped to the timer period.
void Nixie_Left_PWM_set_duty (uint16_t value) {
    // Allow CCR up to ARR+1: in edge-aligned PWM1 the output is high while
    // CNT < CCR, so a compare strictly greater than ARR keeps it high for the
    // whole period (true 100%). Clamping to ARR would cap brightness at
    // ARR/(ARR+1) = 99.6%.
    if (value > NIXIE_ARR + 1U) {
        value = NIXIE_ARR + 1U;
    }

    TIM_SetCompare3 (TIM1, value);
}

// Timer 1 Channel 1 (right dot, PD2). Duty clamped to ARR+1 (true 100%).
void Nixie_Right_PWM_set_duty (uint16_t value) {
    if (value > NIXIE_ARR + 1U) {
        value = NIXIE_ARR + 1U;
    }

    TIM_SetCompare1 (TIM1, value);
}
