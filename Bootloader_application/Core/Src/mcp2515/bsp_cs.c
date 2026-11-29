/*
 * bsp_cs.c
 *
 *  Created on: 19 août 2026
 *      Author: asus
 */
#include "bsp_cs.h"
#include "stm32f4xx_hal.h"
void bsp_cs_low(void){

	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
}
void bsp_cs_high(void){

	HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
}
