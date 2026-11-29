/*
 * mcp2515.h
 *
 * Minimal MCP2515 driver for the CAN bootloader.
 * Standard 11-bit IDs only, 500 kbit/s, polling (no interrupts).
 */

#ifndef MCP2515_H_
#define MCP2515_H_

#include <stdint.h>

/* Set to 1 if the MCP2515 module has a 16 MHz crystal, 0 for 8 MHz */
#define MCP_CRYSTAL_16MHZ   0

/* Return codes */
#define ERROR_OK        0
#define ERROR_FAIL      1
#define ERROR_FAILTX    2
#define ERROR_NOMSG     3

/* Modes */
#define MCP_MODE_NORMAL     0x00
#define MCP_MODE_LOOPBACK   0x40

typedef struct
{
    uint16_t can_id;     /* 11-bit ID */
    uint8_t  can_dlc;    /* 0..8 */
    uint8_t  data[8];
} can_frame;

/* Reset the chip, set 500 kbit/s, accept all frames, go to the given mode */
uint8_t MCP_Init(uint8_t mode);

/* Send one frame. Returns ERROR_OK or ERROR_FAILTX */
uint8_t MCP_Send(can_frame *frame);

/* Read one frame if there is one. Returns ERROR_OK or ERROR_NOMSG */
uint8_t MCP_Receive(can_frame *frame);
uint8_t MCP_ReadRegister(uint8_t reg);

#endif /* MCP2515_H_ */
