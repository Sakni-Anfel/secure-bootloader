/*
 * mcp2515.c
 *
 * Minimal MCP2515 driver for the CAN bootloader (SPI1, chip select via bsp_cs).
 * Uses TX buffer 0 only (the protocol is stop-and-wait)
 * and both RX buffers (RXB0 overflows into RXB1).
 */

#include "MCP2515.h"
#include "bsp_cs.h"
#include <stm32f4xx_hal.h>

extern SPI_HandleTypeDef hspi1;

/* SPI instructions */
#define CMD_RESET       0xC0
#define CMD_READ        0x03
#define CMD_WRITE       0x02
#define CMD_BITMODIFY   0x05
#define CMD_RTS_TXB0    0x81

/* Registers */
#define REG_CANSTAT     0x0E
#define REG_CANCTRL     0x0F
#define REG_CNF3        0x28
#define REG_CNF2        0x29
#define REG_CNF1        0x2A
#define REG_CANINTF     0x2C
#define REG_TXB0CTRL    0x30
#define REG_TXB0SIDH    0x31
#define REG_RXB0CTRL    0x60
#define REG_RXB1CTRL    0x70

/* Bits */
#define TXREQ           0x08    /* TXB0CTRL: frame waiting to be sent */
#define RX0IF           0x01    /* CANINTF: RXB0 has a frame */
#define RX1IF           0x02    /* CANINTF: RXB1 has a frame */
#define MODE_MASK       0xE0    /* CANSTAT: current mode */

/* RXBnCTRL: accept every frame (filters off); RXB0 also rolls over into RXB1 */
#define RXB0_ACCEPT_ALL 0x64
#define RXB1_ACCEPT_ALL 0x60

/* Bit timing for 500 kbit/s */
#if MCP_CRYSTAL_16MHZ
#define CNF1_VALUE      0x00
#define CNF2_VALUE      0xF0
#define CNF3_VALUE      0x86
#else
#define CNF1_VALUE      0x00
#define CNF2_VALUE      0x90
#define CNF3_VALUE      0x82
#endif

#define TX_TIMEOUT_MS   20


/* ---------- SPI helpers ---------- */

static uint8_t spi_byte(uint8_t tx)
{
    uint8_t rx = 0;
    HAL_SPI_TransmitReceive(&hspi1, &tx, &rx, 1, 10);
    return rx;
}

static void write_regs(uint8_t reg, const uint8_t *data, uint8_t n)
{
    bsp_cs_low();
    spi_byte(CMD_WRITE);
    spi_byte(reg);
    for (uint8_t i = 0; i < n; i++)
        spi_byte(data[i]);
    bsp_cs_high();
}

static void write_reg(uint8_t reg, uint8_t value)
{
    write_regs(reg, &value, 1);
}

static void read_regs(uint8_t reg, uint8_t *data, uint8_t n)
{
    bsp_cs_low();
    spi_byte(CMD_READ);
    spi_byte(reg);
    for (uint8_t i = 0; i < n; i++)
        data[i] = spi_byte(0x00);
    bsp_cs_high();
}

static uint8_t read_reg(uint8_t reg)
{
    uint8_t value;
    read_regs(reg, &value, 1);
    return value;
}

/* Change only the bits in 'mask', set them to the matching bits of 'value' */
static void bit_modify(uint8_t reg, uint8_t mask, uint8_t value)
{
    bsp_cs_low();
    spi_byte(CMD_BITMODIFY);
    spi_byte(reg);
    spi_byte(mask);
    spi_byte(value);
    bsp_cs_high();
}


/* ---------- Public functions ---------- */

uint8_t MCP_Init(uint8_t mode)
{
    /* Reset: the chip comes back in configuration mode */
    bsp_cs_low();
    spi_byte(CMD_RESET);
    bsp_cs_high();
    HAL_Delay(10);

    /* 500 kbit/s */
    write_reg(REG_CNF1, CNF1_VALUE);
    write_reg(REG_CNF2, CNF2_VALUE);
    write_reg(REG_CNF3, CNF3_VALUE);

    /* Accept all frames (the ID is checked in software) */
    write_reg(REG_RXB0CTRL, RXB0_ACCEPT_ALL);
    write_reg(REG_RXB1CTRL, RXB1_ACCEPT_ALL);

    /* Leave configuration mode, wait until the chip confirms */
    write_reg(REG_CANCTRL, mode);

    uint32_t start = HAL_GetTick();
    while ((read_reg(REG_CANSTAT) & MODE_MASK) != mode)
    {
        if (HAL_GetTick() - start > 10)
            return ERROR_FAIL;
    }
    return ERROR_OK;
}

uint8_t MCP_Send(can_frame *frame)
{
    uint8_t buf[13];

    if (frame->can_dlc > 8)
        return ERROR_FAILTX;

    /* Previous frame still waiting */
    if (read_reg(REG_TXB0CTRL) & TXREQ)
        return ERROR_FAILTX;

    /* Buffer layout: SIDH, SIDL, EID8, EID0, DLC, data... */
    buf[0] = (uint8_t)(frame->can_id >> 3);
    buf[1] = (uint8_t)((frame->can_id & 0x07) << 5);
    buf[2] = 0;
    buf[3] = 0;
    buf[4] = frame->can_dlc;
    for (uint8_t i = 0; i < frame->can_dlc; i++)
        buf[5 + i] = frame->data[i];

    write_regs(REG_TXB0SIDH, buf, 5 + frame->can_dlc);

    /* Request to send */
    bsp_cs_low();
    spi_byte(CMD_RTS_TXB0);
    bsp_cs_high();

    /* Wait until the frame is sent */
    uint32_t start = HAL_GetTick();
    while (read_reg(REG_TXB0CTRL) & TXREQ)
    {
        if (HAL_GetTick() - start > TX_TIMEOUT_MS)
        {
            /* Nobody acknowledged: cancel the frame */
            bit_modify(REG_TXB0CTRL, TXREQ, 0);
            return ERROR_FAILTX;
        }
    }
    return ERROR_OK;
}

uint8_t MCP_Receive(can_frame *frame)
{
    uint8_t flags = read_reg(REG_CANINTF);
    uint8_t base;
    uint8_t flag;
    uint8_t buf[13];

    if (flags & RX0IF)
    {
        base = REG_RXB0CTRL;
        flag = RX0IF;
    }
    else if (flags & RX1IF)
    {
        base = REG_RXB1CTRL;
        flag = RX1IF;
    }
    else
    {
        return ERROR_NOMSG;
    }

    /* Buffer layout (after the CTRL register): SIDH, SIDL, EID8, EID0, DLC, data... */
    read_regs(base + 1, buf, 13);

    frame->can_id  = ((uint16_t)buf[0] << 3) | (buf[1] >> 5);
    frame->can_dlc = buf[4] & 0x0F;
    if (frame->can_dlc > 8)
        frame->can_dlc = 8;

    for (uint8_t i = 0; i < frame->can_dlc; i++)
        frame->data[i] = buf[5 + i];

    /* Tell the chip the buffer is free again */
    bit_modify(REG_CANINTF, flag, 0);
    bit_modify(0x2D, 0xC0, 0x00);
    return ERROR_OK;
}
uint8_t MCP_ReadRegister(uint8_t reg)
{
    return read_reg(reg);
}
