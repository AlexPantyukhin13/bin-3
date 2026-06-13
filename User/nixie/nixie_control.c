/******************************************************************************
 * File: nixie_control.c
 * Description: Nixie dot state machine -- OFF / static brightness / breathe
 *
 * Breathe timing uses a TIM2-based millisecond tick (g_tick_ms) so the
 * animation is non-blocking.  Speed 1 = 20 ms/step (~10 s full cycle),
 * speed 10 = 2 ms/step (~1 s full cycle).
 *
 * PWM values pass through gamma_correction_values[] for perceptually
 * linear brightness steps.
 ******************************************************************************/

#include "nixie_control.h"
#include "nixie_pwm.h"
#include "gamma_correction.h"

/******************************************************************************
 * Constants
 ******************************************************************************/

#define BREATH_MAX      250     /* index ceiling for gamma_correction_values  */
#define BREATH_MIN      0
#define SPEED_MIN       1
#define SPEED_MAX       10
#define SPEED_DEFAULT   5
#define PERCENT_MIN     1
#define PERCENT_MAX     100

/* Anti-poison: how long both dots are held at full brightness to re-ionise /
   de-poison the cathodes before automatically switching off. */
#define ANTIPOISON_DURATION_MS  30000U

/******************************************************************************
 * Internal state
 ******************************************************************************/

typedef struct {
    NixieMode_t mode;
    uint16_t    duty;           /* raw duty sent to set_duty(), 0-250        */
    int16_t     breath_level;   /* current animation position, 0-250         */
    int16_t     breath_dir;     /* +1 (brightening) or -1 (dimming)          */
} NixieState_t;

static NixieState_t s_ch[2];
static uint8_t      s_breath_speed   = SPEED_DEFAULT;
static uint32_t     s_last_tick_ms   = 0;

/* Jump animation: a single point of light crossfading between the two dots.
   s_jump_level runs BREATH_MIN..BREATH_MAX; the left duty is
   gamma[MAX-level] and the right duty is gamma[level], so level 0 = full
   left (the start position) and level MAX = full right. s_jump_dir bounces
   the level back and forth. Paced by the global breathe speed. */
static uint8_t      s_jump_active    = 0;
static int16_t      s_jump_level     = BREATH_MIN;
static int16_t      s_jump_dir       = 1;

/* Anti-poison: both dots held at full brightness until s_antipoison_until,
   then automatically switched off. s_antipoison_armed defers capturing the
   deadline to the first Update() call, which has the live millisecond tick. */
static uint8_t      s_antipoison_active = 0;
static uint8_t      s_antipoison_armed  = 0;
static uint32_t     s_antipoison_until  = 0;

/******************************************************************************
 * Private helpers
 ******************************************************************************/

/* Map breathe speed (1-10) to milliseconds per animation step. */
static uint32_t breath_interval_ms(uint8_t speed)
{
    return (uint32_t)(22U - (uint32_t)(speed * 2U));  /* 1-->20 ms, 10-->2 ms  */
}

/* Write duty to the correct PWM channel. */
static void apply_duty(NixieChannel_t ch, uint16_t duty)
{
    if (ch == NIXIE_LEFT)
        Nixie_Left_PWM_set_duty(duty);
    else
        Nixie_Right_PWM_set_duty(duty);
}

/* Convert user percent (1-100) to a gamma-corrected PWM duty. */
static uint16_t percent_to_duty(uint8_t percent)
{
    if (percent < PERCENT_MIN) percent = PERCENT_MIN;
    if (percent > PERCENT_MAX) percent = PERCENT_MAX;
    uint16_t idx = (uint16_t)((percent * (uint16_t)BREATH_MAX) / (uint16_t)PERCENT_MAX);
    return (uint16_t)gamma_correction_values[idx];
}

/* Stop the (global, two-dot) jump animation, if running, and blank both dots.
   Called by every per-dot setter so a single-dot command cleanly takes over
   from the coordinated jump. */
static void cancel_jump(void)
{
    if (!s_jump_active)
        return;
    s_jump_active = 0;
    for (int i = 0; i < 2; i++)
    {
        if (s_ch[i].mode == NIXIE_MODE_JUMP)
        {
            s_ch[i].mode = NIXIE_MODE_OFF;
            s_ch[i].duty = 0;
            apply_duty((NixieChannel_t)i, 0);
        }
    }
}

/* Abandon an in-progress anti-poison run without forcing the dots off; the
   caller is taking over both channels and will set their final state. */
static void cancel_antipoison(void)
{
    s_antipoison_active = 0;
    s_antipoison_armed  = 0;
}

/******************************************************************************
 * Public API
 ******************************************************************************/

void Nixie_Control_Init(void)
{
    Nixie_PWM_Init();

    for (int i = 0; i < 2; i++)
    {
        s_ch[i].mode         = NIXIE_MODE_OFF;
        s_ch[i].duty         = 0;
        s_ch[i].breath_level = BREATH_MIN;
        s_ch[i].breath_dir   = 1;
    }

    s_breath_speed = SPEED_DEFAULT;
    s_last_tick_ms = 0;

    s_jump_active  = 0;
    s_jump_level   = BREATH_MIN;
    s_jump_dir     = 1;

    s_antipoison_active = 0;
    s_antipoison_armed  = 0;
    s_antipoison_until  = 0;

    Nixie_Left_PWM_set_duty(0);
    Nixie_Right_PWM_set_duty(0);
}

void Nixie_Control_Update(uint32_t tick_ms)
{
    /* Anti-poison: timed full-brightness burst. Handled independently of the
       animation step interval below. The dots are already held full by
       Nixie_Set_Antipoison(); here we only wait out the deadline. */
    if (s_antipoison_active)
    {
        if (s_antipoison_armed)
        {
            s_antipoison_until = tick_ms + ANTIPOISON_DURATION_MS;
            s_antipoison_armed = 0;
        }
        else if ((int32_t)(tick_ms - s_antipoison_until) >= 0)
        {
            s_antipoison_active = 0;
            Nixie_Set_Off(NIXIE_LEFT);
            Nixie_Set_Off(NIXIE_RIGHT);
        }
    }

    /* Fast exit when nothing is animating. */
    if (!s_jump_active &&
        s_ch[NIXIE_LEFT].mode  != NIXIE_MODE_BREATHE &&
        s_ch[NIXIE_RIGHT].mode != NIXIE_MODE_BREATHE)
    {
        return;
    }

    uint32_t interval = breath_interval_ms(s_breath_speed);
    if ((tick_ms - s_last_tick_ms) < interval)
        return;

    s_last_tick_ms = tick_ms;

    /* Breathe: each dot animates independently. */
    for (int i = 0; i < 2; i++)
    {
        if (s_ch[i].mode != NIXIE_MODE_BREATHE) continue;

        s_ch[i].breath_level += s_ch[i].breath_dir;

        /* Bounce at ceiling. */
        if (s_ch[i].breath_level >= (int16_t)BREATH_MAX)
        {
            s_ch[i].breath_level = (int16_t)BREATH_MAX;
            s_ch[i].breath_dir   = -1;
        }
        /* Bounce at floor. */
        else if (s_ch[i].breath_level <= (int16_t)BREATH_MIN)
        {
            s_ch[i].breath_level = (int16_t)BREATH_MIN;
            s_ch[i].breath_dir   = 1;
        }

        uint16_t duty = (uint16_t)gamma_correction_values[s_ch[i].breath_level];
        apply_duty((NixieChannel_t)i, duty);
    }

    /* Jump: one point of light crossfades between the two dots. */
    if (s_jump_active)
    {
        s_jump_level += s_jump_dir;

        if (s_jump_level >= (int16_t)BREATH_MAX)
        {
            s_jump_level = (int16_t)BREATH_MAX;   /* fully on the right dot */
            s_jump_dir   = -1;
        }
        else if (s_jump_level <= (int16_t)BREATH_MIN)
        {
            s_jump_level = (int16_t)BREATH_MIN;   /* fully on the left dot  */
            s_jump_dir   = 1;
        }

        uint16_t right_duty = (uint16_t)gamma_correction_values[s_jump_level];
        uint16_t left_duty  =
            (uint16_t)gamma_correction_values[(int16_t)BREATH_MAX - s_jump_level];

        Nixie_Left_PWM_set_duty(left_duty);
        Nixie_Right_PWM_set_duty(right_duty);
    }
}

void Nixie_Set_Off(NixieChannel_t ch)
{
    cancel_jump();
    cancel_antipoison();
    s_ch[ch].mode = NIXIE_MODE_OFF;
    s_ch[ch].duty = 0;
    apply_duty(ch, 0);
}

void Nixie_Set_On(NixieChannel_t ch)
{
    cancel_jump();
    cancel_antipoison();
    s_ch[ch].mode = NIXIE_MODE_STATIC;
    s_ch[ch].duty = (uint16_t)gamma_correction_values[BREATH_MAX];
    apply_duty(ch, s_ch[ch].duty);
}

void Nixie_Set_PWM(NixieChannel_t ch, uint8_t percent)
{
    cancel_jump();
    cancel_antipoison();
    s_ch[ch].mode = NIXIE_MODE_STATIC;
    s_ch[ch].duty = percent_to_duty(percent);
    apply_duty(ch, s_ch[ch].duty);
}

void Nixie_Set_Breathe(NixieChannel_t ch)
{
    cancel_jump();
    cancel_antipoison();
    /* Always restart from dark so the first visible change is a ramp-up.
       This gives consistent feel regardless of the previous mode. */
    s_ch[ch].mode         = NIXIE_MODE_BREATHE;
    s_ch[ch].breath_level = BREATH_MIN;
    s_ch[ch].breath_dir   = 1;
    apply_duty(ch, 0);
}

void Nixie_Set_Breathe_Speed(uint8_t speed)
{
    if (speed < SPEED_MIN) speed = SPEED_MIN;
    if (speed > SPEED_MAX) speed = SPEED_MAX;
    s_breath_speed = speed;
}

void Nixie_Set_Jump(void)
{
    cancel_antipoison();

    /* Take over both dots. Start fully on the left dot (level = MIN) and
       ramp toward the right, so the first visible motion is left -> right. */
    s_ch[NIXIE_LEFT].mode  = NIXIE_MODE_JUMP;
    s_ch[NIXIE_RIGHT].mode = NIXIE_MODE_JUMP;

    s_jump_active = 1;
    s_jump_level  = BREATH_MIN;
    s_jump_dir    = 1;

    /* Render the starting frame immediately: left full, right dark. */
    Nixie_Left_PWM_set_duty((uint16_t)gamma_correction_values[BREATH_MAX]);
    Nixie_Right_PWM_set_duty((uint16_t)gamma_correction_values[BREATH_MIN]);
}

void Nixie_Set_Antipoison(void)
{
    /* Re-ionise / de-poison both cathodes: drive both dots to full brightness
       for ANTIPOISON_DURATION_MS, then Update() switches them off. Useful when
       a dot that has sat dark strikes dim ("dark effect"). */
    cancel_jump();

    s_ch[NIXIE_LEFT].mode  = NIXIE_MODE_STATIC;
    s_ch[NIXIE_RIGHT].mode = NIXIE_MODE_STATIC;
    s_ch[NIXIE_LEFT].duty  = (uint16_t)gamma_correction_values[BREATH_MAX];
    s_ch[NIXIE_RIGHT].duty = (uint16_t)gamma_correction_values[BREATH_MAX];

    s_antipoison_active = 1;
    s_antipoison_armed  = 1;   /* deadline captured on the next Update() tick */

    Nixie_Left_PWM_set_duty(s_ch[NIXIE_LEFT].duty);
    Nixie_Right_PWM_set_duty(s_ch[NIXIE_RIGHT].duty);
}
