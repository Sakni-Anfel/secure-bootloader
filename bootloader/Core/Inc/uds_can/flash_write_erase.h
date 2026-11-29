/*
 * flash_write_erase.h
 *
 *  Created on: 29 nov. 2026
 *      Author: asus
 */

#ifndef INC_UDS_CAN_FLASH_WRITE_ERASE_H_
#define INC_UDS_CAN_FLASH_WRITE_ERASE_H_


#include "MCP2515.h"
#include "stdint.h"
#include "string.h"
#include "app_header.h"
#include "main.h"
#include "stm32f4xx_hal.h"
#include "crc32.h"
#include "flash_base.h"
#include "bsp_cs.h"

typedef enum{
	PROGRAM_OK=0,
	PROGRAM_FAIL=1,
	ERASE_OK=4,
	ERASE_FAIL=5,

}FLASHSTAT;

uint8_t write_to_flash_can_uds(uint32_t address ,const uint8_t * data, uint32_t data_len);
uint8_t erase_flash_can_uds(void);

#endif /* INC_UDS_CAN_FLASH_WRITE_ERASE_H_ */
