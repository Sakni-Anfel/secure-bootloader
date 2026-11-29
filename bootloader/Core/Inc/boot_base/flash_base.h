/*
 * flash_base.h
 *
 *  Created on: 18 nov. 2026
 *      Author: asus
 */

#ifndef INC_FLASH_BASE_H_
#define INC_FLASH_BASE_H_

#define FLASH_BASE_START		 (0x08000000U)
#define FLASH_END_BASE	(0x08080000U)
#define APP_HEADER_START	(0x0800C000U)
#define APP_START		  (0x08010000U)
#define BOTTOM_RAM 	(0x20000000U)
#define TOP_RAM		(0x20018000U)
#define APP_MAX_SIZE	(448U * 1024U)
#endif /* INC_FLASH_BASE_H_ */
