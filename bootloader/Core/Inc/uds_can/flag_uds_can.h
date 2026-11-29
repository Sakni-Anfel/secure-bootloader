/*
 * flag_ota.c
 *
 *  Created on: 23 nov. 2026
 *      Author: asus
 */

#ifndef INC_UDS_CAN_FLAG_UDS_CAN_H_
#define INC_UDS_CAN_FLAG_UDS_CAN_H_

#include "main.h"
#include "boot_base/bl_jump.h"
#include "boot_base/crc32.h"
#include "boot_base/flash_base.h"
#include "isotp.h"
#include "boot_protocol_can_uds.h"
#include "MCP2515.h"
 #define OTA_FLAG	0xDEADBEEFUL
#define OTA_FLAG_RESET	0


void clear_flag_can_uds();
void update_program_can_uds(void);
uint32_t read_flag_can_uds();


#endif /* INC_UDS_CAN_FLAG_UDS_CAN_H_ */
