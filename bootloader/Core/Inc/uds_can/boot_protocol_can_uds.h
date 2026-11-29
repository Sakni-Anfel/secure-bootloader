

#ifndef INC_UDS_CAN_BOOT_PROTOCOL_CAN_UDS_H_
#define INC_UDS_CAN_BOOT_PROTOCOL_CAN_UDS_H_

#include "mcp2515/MCP2515.h"
#include "string.h"
#include "boot_base/app_header.h"
#include "stm32f4xx_hal.h"
#include "boot_base/crc32.h"
#include "mcp2515/bsp_cs.h"
#include "flag_uds_can.h"
#include <stdint.h>
#include "isotp.h"
#include "main.h"
#include "boot_base/flash_base.h"
#include "flash_write_erase.h"
#include "uECC.h"
#define ECDSA_SIG_SIZE  64U

/* CAN IDs (Standard UDS Physical Addressing) */
#define UDS_RX_CAN_ID           0x7E0U   // ESP32 -> STM32
#define UDS_TX_CAN_ID           0x7E8U   // STM32 -> ESP32

/* UDS Service IDs (Requests) */
#define UDS_SID_SESSION_CTRL    0x10U
#define UDS_SID_ECU_RESET       0x11U
#define UDS_SID_ROUTINE_CTRL    0x31U
#define UDS_SID_REQ_DOWNLOAD    0x34U
#define UDS_SID_TRANSFER_DATA   0x36U
#define UDS_SID_TRANSFER_EXIT   0x37U

/* UDS Negative Response Codes (NRC) */
#define UDS_NRC_SERVICE_NOT_SUPP    0x11U
#define UDS_NRC_SUBFUNC_NOT_SUPP    0x12U
#define UDS_NRC_INVALID_LENGTH      0x13U
#define UDS_NRC_SEQUENCE_ERROR      0x24U
#define UDS_NRC_OUT_OF_RANGE        0x31U
#define UDS_NRC_PROGRAMMING_FAIL    0x72U
#define UDS_NRC_WRONG_SEQ_COUNTER   0x73U

/* Bootloader UDS State Machine */
typedef enum {
    UDS_STATE_IDLE = 0,
    UDS_STATE_PROGRAMMING,
    UDS_STATE_ERASED,
    UDS_STATE_DOWNLOADING
} UdsState_t;


void Uds_Init(void);
void Uds_HandleRequest(IsoTpLink *link, const uint8_t *req, uint16_t len);
uint8_t Verify_Received_App(uint32_t total_received_bytes);

#endif /* INC_UDS_CAN_BOOT_PROTOCOL_CAN_UDS_H_ */

