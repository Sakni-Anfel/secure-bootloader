/*
 * app_header.h
 *
 *  Created on: 19 nov. 2026
 *      Author: asus
 */

#ifndef INC_APP_HEADER_H_
#define INC_APP_HEADER_H_

#include "flash_base.h"
#define IDENTIFIER	0xABDCF145
typedef struct {

	uint32_t ota_flag; // will be set by the application after it successfully the receive the firmware from server(pc)
	uint32_t crc; //crc32
	uint32_t version;
	uint32_t identifier ;
	uint32_t size;
	uint8_t signature[64];

}app_header;
#endif /* INC_APP_HEADER_H_ */
