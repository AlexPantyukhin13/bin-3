/******************************************************************************
 * File: cmd_handler.c
 * Description: Nixie dot command dispatcher (see cmd_handler.h, docs/commands.md).
 *
 * Frame layout (after HDLC de-framing, CRC already verified by minihdlc):
 *   frame[0] = CMD byte
 *   frame[1] = PARAM byte -- present only for PWM (_2) and SET_SPEED (0x40)
 *
 * Length validation: PWM/SET_SPEED require length == 2, all other commands
 * require length == 1. Frames failing validation are silently dropped.
 ******************************************************************************/

#include "cmd_handler.h"
#include "nixie/nixie_control.h"
#include "hdlc/minihdlc.h"
#include "debug.h"

/* UART (PD5, 115200) trace of every dispatched frame -- set to 1 to debug */
#define CMD_DEBUG_LOG   0

/* Does this command carry a one-byte parameter? */
static uint8_t cmd_has_param(uint8_t cmd)
{
    if (cmd == CMD_SET_SPEED)
        return 1;
    return ((cmd & 0x0F) == 0x02);  /* _2 = PWM action */
}

/* Queue an HDLC [RESP, CMD] reply; the master clocks it out on its next
   transfer. */
static void send_response(uint8_t resp, uint8_t cmd)
{
    uint8_t payload[2] = { resp, cmd };
    minihdlc_send_frame(payload, 2);

#if CMD_DEBUG_LOG
    printf("cmd 0x%02X -> %s\r\n", cmd, (resp == RESP_ACK) ? "ACK" : "NAK");
#endif
}

void Cmd_Frame_Handler(const uint8_t *frame, uint16_t length)
{
    if (length == 0)
        return;

    uint8_t cmd = frame[0];

    /* Validate frame length against command type. */
    if (cmd_has_param(cmd))
    {
        if (length != 2)
        {
            send_response(RESP_NAK, cmd);
            return;
        }
    }
    else if (length != 1)
    {
        send_response(RESP_NAK, cmd);
        return;
    }

    uint8_t param = cmd_has_param(cmd) ? frame[1] : 0;

    switch (cmd)
    {
        /* Left dot */
        case CMD_LEFT_OFF:      Nixie_Set_Off(NIXIE_LEFT);            break;
        case CMD_LEFT_ON:       Nixie_Set_On(NIXIE_LEFT);             break;
        case CMD_LEFT_PWM:      Nixie_Set_PWM(NIXIE_LEFT, param);     break;
        case CMD_LEFT_BREATHE:  Nixie_Set_Breathe(NIXIE_LEFT);        break;

        /* Right dot */
        case CMD_RIGHT_OFF:     Nixie_Set_Off(NIXIE_RIGHT);           break;
        case CMD_RIGHT_ON:      Nixie_Set_On(NIXIE_RIGHT);            break;
        case CMD_RIGHT_PWM:     Nixie_Set_PWM(NIXIE_RIGHT, param);    break;
        case CMD_RIGHT_BREATHE: Nixie_Set_Breathe(NIXIE_RIGHT);       break;

        /* Both dots */
        case CMD_BOTH_OFF:
            Nixie_Set_Off(NIXIE_LEFT);
            Nixie_Set_Off(NIXIE_RIGHT);
            break;
        case CMD_BOTH_ON:
            Nixie_Set_On(NIXIE_LEFT);
            Nixie_Set_On(NIXIE_RIGHT);
            break;
        case CMD_BOTH_PWM:
            Nixie_Set_PWM(NIXIE_LEFT, param);
            Nixie_Set_PWM(NIXIE_RIGHT, param);
            break;
        case CMD_BOTH_BREATHE:
            Nixie_Set_Breathe(NIXIE_LEFT);
            Nixie_Set_Breathe(NIXIE_RIGHT);
            break;
        case CMD_BOTH_JUMP:
            Nixie_Set_Jump();
            break;
        case CMD_BOTH_ANTIPOISON:
            Nixie_Set_Antipoison();
            break;

        /* Global */
        case CMD_SET_SPEED:
            Nixie_Set_Breathe_Speed(param);
            break;

        default:
            /* Unknown command. */
            send_response(RESP_NAK, cmd);
            return;
    }

    send_response(RESP_ACK, cmd);
}
