/******************************************************************************
 * File: spi_slave.c
 * Description: SPI slave driver source file for CH32V003F4P6
 ******************************************************************************/

#include "spi_slave.h"

// Global circular buffers
CircularBuffer_t rx_circ_buffer = {0};
CircularBuffer_t tx_circ_buffer = {0};

#include "irq_critical.h"

/******************************************************************************
 * Function: SPI1_GPIO_Init
 * Description: Initialize GPIO pins for SPI1 slave mode on CH32V003F4P6
 ******************************************************************************/
void SPI1_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    // Enable GPIOC clock (SPI1 pins are on Port C for CH32V003)
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);

    // Configure SPI1_NSS (PC1) as input floating
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    // Configure SPI1_SCK (PC5) as input floating
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    // Configure SPI1_MISO (PC7) as alternate function push-pull
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_7;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    // Configure SPI1_MOSI (PC6) as input floating
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOC, &GPIO_InitStructure);
}

/******************************************************************************
 * Function: SPI1_Slave_Init
 * Description: Initialize SPI1 in slave mode
 ******************************************************************************/
void SPI1_Slave_Init(void)
{
    SPI_InitTypeDef SPI_InitStructure = {0};

    // Enable SPI1 clock
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SPI1, ENABLE);

    // SPI1 configuration
    SPI_InitStructure.SPI_Direction = SPI_Direction_2Lines_FullDuplex;
    SPI_InitStructure.SPI_Mode = SPI_Mode_Slave;
    SPI_InitStructure.SPI_DataSize = SPI_DataSize_8b;
    
    // Configure SPI mode based on SPI_MODE definition
#if (SPI_MODE == 0)
    SPI_InitStructure.SPI_CPOL = SPI_CPOL_Low;
    SPI_InitStructure.SPI_CPHA = SPI_CPHA_1Edge;
#elif (SPI_MODE == 1)
    SPI_InitStructure.SPI_CPOL = SPI_CPOL_Low;
    SPI_InitStructure.SPI_CPHA = SPI_CPHA_2Edge;
#elif (SPI_MODE == 2)
    SPI_InitStructure.SPI_CPOL = SPI_CPOL_High;
    SPI_InitStructure.SPI_CPHA = SPI_CPHA_1Edge;
#elif (SPI_MODE == 3)
    SPI_InitStructure.SPI_CPOL = SPI_CPOL_High;
    SPI_InitStructure.SPI_CPHA = SPI_CPHA_2Edge;
#else
    #error "Invalid SPI_MODE! Must be 0, 1, 2, or 3"
#endif
    
    SPI_InitStructure.SPI_NSS = SPI_NSS_Hard;           // Hardware NSS management
    SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_2; // Not used in slave mode
    SPI_InitStructure.SPI_FirstBit = SPI_FirstBit_MSB;  // MSB transmitted first
    SPI_InitStructure.SPI_CRCPolynomial = 7;

    SPI_Init(SPI1, &SPI_InitStructure);

    // Initialize circular buffers
    CircBuf_Init(&rx_circ_buffer);
    CircBuf_Init(&tx_circ_buffer);

    // Enable SPI1
    SPI_Cmd(SPI1, ENABLE);
}

/******************************************************************************
 * Function: SPI1_IRQ_Init
 * Description: Initialize SPI1 interrupts
 ******************************************************************************/
void SPI1_IRQ_Init(void)
{
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    // Enable SPI1 RX interrupt only; TXE is enabled on demand by SPI_Send_Data
    SPI_I2S_ITConfig(SPI1, SPI_I2S_IT_RXNE, ENABLE);

    // Configure NVIC for SPI1
    NVIC_InitStructure.NVIC_IRQChannel = SPI1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

/******************************************************************************
 * Function: SPI1_IRQHandler
 * Description: SPI1 interrupt handler with circular buffer
 ******************************************************************************/
void SPI1_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void SPI1_IRQHandler(void)
{
    // Check if RX buffer is not empty
    if(SPI_I2S_GetITStatus(SPI1, SPI_I2S_IT_RXNE) != RESET)
    {
        // Read received data
        uint8_t received_data = SPI_I2S_ReceiveData(SPI1);
        
        // Store in circular buffer
        if(!CircBuf_Write(&rx_circ_buffer, received_data))
        {
            // Buffer overflow - data lost
            // You can add error handling here (e.g., set error flag)
        }

        // Feed the transmitter only while a transaction is actually
        // clocking (RXNE proves it). Enabling TXE while the bus is idle
        // drains the whole TX buffer into the void: with no clocks the
        // CH32 re-raises TXE after every DR write and the bytes
        // overwrite each other.
        if(CircBuf_Available(&tx_circ_buffer) > 0)
        {
            SPI_I2S_ITConfig(SPI1, SPI_I2S_IT_TXE, ENABLE);
        }
    }
    
    // Check if TX buffer is empty and we have data to send
    if(SPI_I2S_GetITStatus(SPI1, SPI_I2S_IT_TXE) != RESET)
    {
        uint8_t tx_data;
        
        // Try to read from TX circular buffer
        if(CircBuf_Read(&tx_circ_buffer, &tx_data))
        {
            // Send data
            SPI_I2S_SendData(SPI1, tx_data);
        }
        else
        {
            // Buffer empty: just disable the TX interrupt. Do NOT stuff a
            // default byte into DR -- that injects stray 0x00s into the
            // middle of a response when queueing races this ISR.
            SPI_I2S_ITConfig(SPI1, SPI_I2S_IT_TXE, DISABLE);
        }
    }
}

/******************************************************************************
 * Function: SPI_Send_Data
 * Description: Queue data for transmission (non-blocking)
 * Parameters: data - pointer to data array
 *             length - number of bytes to send
 * Returns: Number of bytes actually queued
 ******************************************************************************/
uint16_t SPI_Send_Data(uint8_t *data, uint16_t length)
{
    uint16_t count = 0;

    // Critical section: ISR also accesses tx_circ_buffer
    uint32_t irq_state = enter_critical();

    for(uint16_t i = 0; i < length; i++)
    {
        if(CircBuf_Write(&tx_circ_buffer, data[i]))
        {
            count++;
        }
        else
        {
            // Buffer full
            break;
        }
    }

    // NOTE: TXE is intentionally NOT enabled here. The RXNE handler
    // enables it once the master starts clocking -- enabling it while the
    // bus is idle would drain the buffer instantly (see ISR comment).

    exit_critical(irq_state);

    return count;
}

/******************************************************************************
 * Function: SPI_Receive_Data
 * Description: Read received data from circular buffer
 * Parameters: data - pointer to destination buffer
 *             max_length - maximum number of bytes to read
 * Returns: Number of bytes actually read
 ******************************************************************************/
uint16_t SPI_Receive_Data(uint8_t *data, uint16_t max_length)
{
    uint16_t count = 0;

    // Critical section: ISR also accesses rx_circ_buffer
    uint32_t irq_state = enter_critical();

    for(uint16_t i = 0; i < max_length; i++)
    {
        if(CircBuf_Read(&rx_circ_buffer, &data[i]))
        {
            count++;
        }
        else
        {
            // No more data available
            break;
        }
    }

    exit_critical(irq_state);

    return count;
}

/******************************************************************************
 * Function: SPI_Available
 * Description: Get number of bytes available to read
 * Returns: Number of bytes in RX buffer
 ******************************************************************************/
uint16_t SPI_Available(void)
{
    uint16_t available;

    uint32_t irq_state = enter_critical();
    available = CircBuf_Available(&rx_circ_buffer);
    exit_critical(irq_state);

    return available;
}

/******************************************************************************
 * Function: SPI_TX_FreeSpace
 * Description: Get free space in TX buffer
 * Returns: Number of free bytes in TX buffer
 ******************************************************************************/
uint16_t SPI_TX_FreeSpace(void)
{
    uint16_t free_space;

    uint32_t irq_state = enter_critical();
    free_space = CircBuf_FreeSpace(&tx_circ_buffer);
    exit_critical(irq_state);

    return free_space;
}
