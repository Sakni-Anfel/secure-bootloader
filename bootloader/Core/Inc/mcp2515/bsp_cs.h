/*
 * bsp_cs.h
 *
 * Board support package: chip-select control for MCP2515 CAN controller
 * on SPI1, PA4.
 *
 *  Created on: 19 août 2026
 *      Author: Anfel
 */
#ifndef INC_BSP_CS_H_
#define INC_BSP_CS_H_


void bsp_cs_low(void);
void bsp_cs_high(void);


#endif /* INC_BSP_CS_H_ */
