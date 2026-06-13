/******************************************************************************
 * File: circular_buffer.h
 * Description: Fixed-size byte FIFO (power-of-2 capacity, mask-based wrap).
 *
 * Concurrency: these functions are NOT atomic. When a buffer is shared
 * between an ISR and main context (as the SPI driver does), the main-context
 * side must wrap calls in __disable_irq()/__enable_irq(). See the SPI_*
 * wrappers in spi_slave.c -- application code should use those, not these.
 ******************************************************************************/

#ifndef __CIRCULAR_BUFFER_H
#define __CIRCULAR_BUFFER_H

#include <stdint.h>

// Buffer size for circular buffer (must be power of 2 for efficiency)
#define CIRC_BUFFER_SIZE 64
#define CIRC_BUFFER_MASK (CIRC_BUFFER_SIZE - 1)

/******************************************************************************
 * Circular Buffer Structure
 ******************************************************************************/
typedef struct {
    volatile uint8_t buffer[CIRC_BUFFER_SIZE];
    volatile uint16_t head;     // Write position
    volatile uint16_t tail;     // Read position
    volatile uint16_t count;    // Number of items in buffer
} CircularBuffer_t;

/******************************************************************************
 * Function Prototypes
 ******************************************************************************/

/* Reset the buffer to empty. Must be called before first use. */
void CircBuf_Init(CircularBuffer_t *cb);

/* Append one byte. Returns 1 on success, 0 if the buffer is full. */
uint8_t CircBuf_Write(CircularBuffer_t *cb, uint8_t data);

/* Pop the oldest byte into *data. Returns 1 on success, 0 if empty. */
uint8_t CircBuf_Read(CircularBuffer_t *cb, uint8_t *data);

/* Copy the oldest byte into *data without removing it. 1 = ok, 0 = empty. */
uint8_t CircBuf_Peek(CircularBuffer_t *cb, uint8_t *data);

/* 1 if the buffer holds no bytes. */
uint8_t CircBuf_IsEmpty(CircularBuffer_t *cb);

/* 1 if the buffer cannot accept more bytes. */
uint8_t CircBuf_IsFull(CircularBuffer_t *cb);

/* Number of bytes currently stored. */
uint16_t CircBuf_Available(CircularBuffer_t *cb);

/* Number of bytes that can still be written. */
uint16_t CircBuf_FreeSpace(CircularBuffer_t *cb);

/* Discard all stored bytes. */
void CircBuf_Flush(CircularBuffer_t *cb);

#endif /* __CIRCULAR_BUFFER_H */
