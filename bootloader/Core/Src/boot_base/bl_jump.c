/*
 * bl_jump.c
 *
 *  Created on: 18 nov. 2026
 *      Author: asus
 */

#include "main.h"
#include "bl_jump.h"
#include "flash_base.h"
#include "app_header.h"
#include "crc32.h"
typedef void (*pFunction) (void );
void JumpToApplication (void){

	uint32_t appstack;
	uint32_t reststack;
	pFunction appEntery;
//read application stack pointer
	reststack= *(volatile uint32_t *)(APP_START + 4);
	appstack= *(volatile uint32_t *)APP_START;
	if (( reststack < FLASH_END_BASE && reststack >= APP_START )&& (appstack >= BOTTOM_RAM && appstack <= TOP_RAM)){
		//read reset handler address
			appEntery= (pFunction)reststack;
			//disable all the interrupts
			__disable_irq();
			for (uint8_t i=0; i<8; i++){
			NVIC->ICER[i] =0xffffffff;
			NVIC->ICPR[i]= 0xffffffff;}
			HAL_RCC_DeInit();
			HAL_DeInit();
			//disable systick
			SysTick->CTRL=0;
			SysTick->LOAD=0;
			SysTick->VAL=0;
			SCB->ICSR=SCB_ICSR_PENDSTCLR_Msk;
			SCB->ICSR=SCB_ICSR_PENDSVCLR_Msk;

			//set main stack pointer
			SCB->VTOR = APP_START;
			__DSB();
			__ISB();
			__set_MSP(appstack);
			  __enable_irq();
			  __asm volatile (
			              "MSR msp, %0 \n"
			              "BX  %1      \n"
			              :
			              : "r" (appstack), "r" (reststack)
			              :
			          );

	}
}
int application_validation(void){
	uint32_t HEADER_APP=APP_HEADER_START;
	const app_header *header= (const app_header *)HEADER_APP;
	if (header->identifier != IDENTIFIER){
		return IDENTIFIER_DECLINE;
	}
	uint32_t reset_handler = *(uint32_t *)(APP_START + 4);
	if ( (reset_handler >= FLASH_END_BASE || reset_handler < APP_START ) || ((reset_handler & 1)==0))
		return RESET_ERROR ;
	if( (header ->size > APP_MAX_SIZE) || header->size==0)
		return SIZE_ERROR;
	uint32_t app_sp = *(uint32_t *)APP_START;
	if (app_sp > TOP_RAM || app_sp < BOTTOM_RAM)
			return STACK_ERROR;
if (Boot_VerifySignature(APP_START, header->size, header->signature) != 1U)
		return CRC_ERROR;

	return BOOTLOADER_OK;
}
