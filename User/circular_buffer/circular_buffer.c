#include "circular_buffer.h"

/******************************************************************************
 * Function: CircBuf_Init
 * Description: Initialize circular buffer
 ******************************************************************************/
void CircBuf_Init(CircularBuffer_t *cb)
{
    cb->head = 0;
    cb->tail = 0;
    cb->count = 0;
}

/******************************************************************************
 * Function: CircBuf_Write
 * Description: Write data to circular buffer
 * Returns: 1 if successful, 0 if buffer is full
 ******************************************************************************/
uint8_t CircBuf_Write(CircularBuffer_t *cb, uint8_t data)
{
    if(cb->count >= CIRC_BUFFER_SIZE)
    {
        // Buffer is full
        return 0;
    }
    
    cb->buffer[cb->head] = data;
    cb->head = (cb->head + 1) & CIRC_BUFFER_MASK;
    cb->count++;
    
    return 1;
}

/******************************************************************************
 * Function: CircBuf_Read
 * Description: Read data from circular buffer
 * Returns: 1 if successful, 0 if buffer is empty
 ******************************************************************************/
uint8_t CircBuf_Read(CircularBuffer_t *cb, uint8_t *data)
{
    if(cb->count == 0)
    {
        // Buffer is empty
        return 0;
    }
    
    *data = cb->buffer[cb->tail];
    cb->tail = (cb->tail + 1) & CIRC_BUFFER_MASK;
    cb->count--;
    
    return 1;
}

/******************************************************************************
 * Function: CircBuf_Peek
 * Description: Read data without removing it from buffer
 * Returns: 1 if successful, 0 if buffer is empty
 ******************************************************************************/
uint8_t CircBuf_Peek(CircularBuffer_t *cb, uint8_t *data)
{
    if(cb->count == 0)
    {
        // Buffer is empty
        return 0;
    }
    
    *data = cb->buffer[cb->tail];
    return 1;
}

/******************************************************************************
 * Function: CircBuf_IsEmpty
 * Description: Check if buffer is empty
 ******************************************************************************/
uint8_t CircBuf_IsEmpty(CircularBuffer_t *cb)
{
    return (cb->count == 0);
}

/******************************************************************************
 * Function: CircBuf_IsFull
 * Description: Check if buffer is full
 ******************************************************************************/
uint8_t CircBuf_IsFull(CircularBuffer_t *cb)
{
    return (cb->count >= CIRC_BUFFER_SIZE);
}

/******************************************************************************
 * Function: CircBuf_Available
 * Description: Get number of bytes available to read
 ******************************************************************************/
uint16_t CircBuf_Available(CircularBuffer_t *cb)
{
    return cb->count;
}

/******************************************************************************
 * Function: CircBuf_FreeSpace
 * Description: Get free space in buffer
 ******************************************************************************/
uint16_t CircBuf_FreeSpace(CircularBuffer_t *cb)
{
    return (CIRC_BUFFER_SIZE - cb->count);
}

/******************************************************************************
 * Function: CircBuf_Flush
 * Description: Clear all data from buffer
 ******************************************************************************/
void CircBuf_Flush(CircularBuffer_t *cb)
{
    cb->head = 0;
    cb->tail = 0;
    cb->count = 0;
}
