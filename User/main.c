/******************************************************************************
 * File: main.c
 * Description: CH32V003F4P6 SPI slave -- nixie dot controller.
 *
 * Data path:
 *   SPI master --> SPI1 (slave, IRQ + circular buffers)
 *             --> minihdlc decoder (CRC-CCITT-16)
 *             --> Cmd_Frame_Handler (docs/commands.md)
 *             --> nixie_control state machine --> TIM1 PWM (left PC3, right PD2)
 ******************************************************************************/

#include "debug.h"
#include "ch32v00x.h"
#include "spi/spi_slave.h"
#include "tick/tick.h"
#include "hdlc/minihdlc.h"
#include "nixie/nixie_control.h"
#include "cmd/cmd_handler.h"

/* Debug: print every byte received over SPI to UART (PD5, 115200).
   Very noisy and slow (~520 us per byte) -- keep 0 in production builds. */
#define SPI_RX_DEBUG    0

/******************************************************************************
 * SPI --> minihdlc sendchar bridge.
 *
 * minihdlc emits the response frame one byte at a time. Queueing bytes into
 * the SPI TX buffer one-by-one races the TXE ISR (it can run between two
 * queue operations and corrupt the stream), so we accumulate the whole frame
 * here and flush it with a single atomic SPI_Send_Data() call.
 ******************************************************************************/
#define TX_ACC_SIZE 32
static uint8_t  tx_acc[TX_ACC_SIZE];
static uint16_t tx_acc_len = 0;

static void SPI_Sendchar(uint8_t data)
{
    if(tx_acc_len < TX_ACC_SIZE)
        tx_acc[tx_acc_len++] = data;
}

/******************************************************************************
 * Function: main
 * Description: Main function
 ******************************************************************************/
int main(void)
{
    // Initialize system
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();

    // Debug purpose
    Delay_Init();
    USART_Printf_Init(115200);

    // 1 ms tick (TIM2) for non-blocking nixie animation
    Tick_Init();

    // Nixie PWM (TIM1) + state machine, both dots OFF
    Nixie_Control_Init();

    // Initialize SPI GPIO
    SPI1_GPIO_Init();

    // Initialize SPI1 as slave
    SPI1_Slave_Init();

    // Preload the TX data register so the very first clocked-out byte is
    // defined. 0x7E (HDLC flag) is chosen deliberately: stale bytes that
    // leak into the master's read window are then valid inter-frame fill
    // that any HDLC de-framer ignores.
    SPI_I2S_SendData(SPI1, 0x7E);

    // HDLC framing: TX goes out over SPI, complete frames go to the dispatcher
    minihdlc_init(SPI_Sendchar, Cmd_Frame_Handler);

    // Initialize SPI interrupts
    SPI1_IRQ_Init();

    printf("Nixie controller started!");

    // Main loop
    while(1)
    {
        // Feed received SPI bytes into the HDLC decoder;
        // Cmd_Frame_Handler() fires on each complete valid frame
        uint8_t byte;
        while(SPI_Receive_Data(&byte, 1) == 1)
        {
#if SPI_RX_DEBUG
            printf("rx %02X\r\n", byte);
#endif
            minihdlc_char_receiver(byte);

            // A complete frame was dispatched and a response was emitted:
            // queue it as one atomic block.
            if(tx_acc_len > 0)
            {
                SPI_Send_Data(tx_acc, tx_acc_len);
                tx_acc_len = 0;
            }
        }

        // Advance breathe animation (no-op unless a dot is in breathe mode)
        Nixie_Control_Update(g_tick_ms);
    }
}
