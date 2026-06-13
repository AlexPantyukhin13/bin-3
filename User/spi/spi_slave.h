/******************************************************************************
 * File: spi_slave.h
 * Description: SPI slave driver header file for CH32V003F4P6
 * 
 * Hardware Connections:
 * SPI1_NSS  - PC1
 * SPI1_SCK  - PC5
 * SPI1_MISO - PC7
 * SPI1_MOSI - PC6
 * 
 * Note: CH32V003F4P6 has different pinout than CH32V033
 ******************************************************************************/

#ifndef __SPI_SLAVE_H
#define __SPI_SLAVE_H

#include "ch32v00x.h"
#include "circular_buffer/circular_buffer.h"

/******************************************************************************
 * Configuration
 ******************************************************************************/
// SPI Mode Configuration
// Mode 0: CPOL=0, CPHA=0 (Clock idle low, capture on first edge)
// Mode 1: CPOL=0, CPHA=1 (Clock idle low, capture on second edge)
// Mode 2: CPOL=1, CPHA=0 (Clock idle high, capture on first edge)
// Mode 3: CPOL=1, CPHA=1 (Clock idle high, capture on second edge)
#define SPI_MODE    0   // Default: Mode 0

/******************************************************************************
 * Function Prototypes
 *
 * Driver model: interrupt-driven SPI1 slave with two 64-byte circular
 * buffers. RXNE stores incoming bytes; the transmitter is fed by the TXE
 * interrupt, which is enabled ONLY from the RXNE handler while the master
 * is actually clocking (enabling TXE on an idle bus drains the TX buffer
 * into the data register instantly).
 *
 * All SPI_* functions below are safe to call from main context; they guard
 * buffer access with __disable_irq()/__enable_irq() internally.
 ******************************************************************************/

/* Configure NSS/SCK/MOSI as inputs and MISO as AF push-pull. Call first. */
void SPI1_GPIO_Init(void);

/* Configure and enable SPI1 in slave mode (mode SPI_MODE, 8-bit, MSB first,
   hardware NSS) and reset both circular buffers. */
void SPI1_Slave_Init(void);

/* Enable the RXNE interrupt and the SPI1 NVIC channel. Call last, after the
   TX preload byte has been written. */
void SPI1_IRQ_Init(void);

/* Queue up to `length` bytes for transmission. Returns the number actually
   queued (less than `length` if the TX buffer fills). The queued bytes start
   leaving on the NEXT master transfer; while idle nothing is transmitted.
   Queue a complete response frame in ONE call -- per-byte queueing races the
   ISR. */
uint16_t SPI_Send_Data(uint8_t *data, uint16_t length);

/* Pop up to `max_length` received bytes into `data`. Returns the count. */
uint16_t SPI_Receive_Data(uint8_t *data, uint16_t max_length);

/* Number of received bytes waiting in the RX buffer. */
uint16_t SPI_Available(void);

/* Free space (bytes) in the TX buffer. */
uint16_t SPI_TX_FreeSpace(void);

#endif /* __SPI_SLAVE_H */
