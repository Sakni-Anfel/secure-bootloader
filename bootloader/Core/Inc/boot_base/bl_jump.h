/*
 * bl_jump.h
 *
 *  Created on: 18 nov. 2026
 *      Author: asus
 */

#ifndef INC_BL_JUMP_H_
#define INC_BL_JUMP_H_
#include "uECC.h"

void JumpToApplication (void);
int application_validation(void);
typedef enum {
	BOOTLOADER_OK=0,
	IDENTIFIER_DECLINE=1,
	RESET_ERROR=2,
	SIZE_ERROR=3,
	CRC_ERROR=4,
	STACK_ERROR=5,
}validation_error ;
#endif /* INC_BL_JUMP_H_ */
