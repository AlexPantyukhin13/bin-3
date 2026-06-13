/******************************************************************************
 * File: cmd_handler.h
 * Description: Nixie dot command dispatcher -- miniHDLC frame handler.
 *              Command encoding: high nibble = target, low nibble = action
 *              (see docs/commands.md).
 ******************************************************************************/

#ifndef __CMD_HANDLER_H
#define __CMD_HANDLER_H

#include <stdint.h>

#define CMD_LEFT_OFF        0x10
#define CMD_LEFT_ON         0x11
#define CMD_LEFT_PWM        0x12
#define CMD_LEFT_BREATHE    0x13

#define CMD_RIGHT_OFF       0x20
#define CMD_RIGHT_ON        0x21
#define CMD_RIGHT_PWM       0x22
#define CMD_RIGHT_BREATHE   0x23

#define CMD_BOTH_OFF        0x30
#define CMD_BOTH_ON         0x31
#define CMD_BOTH_PWM        0x32
#define CMD_BOTH_BREATHE    0x33
#define CMD_BOTH_JUMP       0x34    /* light crossfades between both dots */
#define CMD_BOTH_ANTIPOISON 0x35    /* timed full-brightness cathode cleanse */

#define CMD_SET_SPEED       0x40

/* Responses (HDLC frame: [RESP, CMD]) sent back over SPI after each frame */
#define RESP_ACK            0x06    /* command accepted and executed */
#define RESP_NAK            0x15    /* unknown command or bad frame length */

/* minihdlc frame_handler callback: frame[0] = CMD, frame[1] = optional PARAM.
   Replies with an ACK/NAK frame; frames with bad CRC are dropped by minihdlc
   before reaching this handler (no reply). */
void Cmd_Frame_Handler(const uint8_t *frame, uint16_t length);

#endif /* __CMD_HANDLER_H */
