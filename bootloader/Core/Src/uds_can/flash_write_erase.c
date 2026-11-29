/*
 * flash_write_erase.c
 *
 *  Created on: 29 nov. 2026
 *      Author: asus
 */


#include "flash_write_erase.h"

uint8_t write_to_flash_can_uds(uint32_t address ,const uint8_t * data, uint32_t data_len){
	uint32_t word;
	uint8_t stat = PROGRAM_OK;
	HAL_FLASH_Unlock();
	/* Clear any pending flash error flags in FLASH->SR before programming */
	    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
	                           FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
	for(uint32_t i =0 ;i< data_len ;i+=4){
		uint8_t buff[4] = {0xFF, 0xFF, 0xFF, 0xFF};

		for (uint32_t k =0; k <= 3 ;k++){

			if (i+k < data_len){
				buff[k]= data[i+k];

			}

		}
		word=(uint32_t)buff[0]|((uint32_t)buff[1] <<8)| ((uint32_t)buff[2]<<16)|((uint32_t)buff[3]<<24);
		if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address+i, word) != HAL_OK){
									stat= PROGRAM_FAIL;
									break;
								}
	}

HAL_FLASH_Lock();
	return stat;
}

uint8_t erase_flash_can_uds(void){
	uint8_t stat = ERASE_OK;
	HAL_FLASH_Unlock();
	/* Clear any leftover error flags in FLASH->SR */
	    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
	                           FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
		uint32_t sectorerror=0;
		FLASH_EraseInitTypeDef flasherase;
		flasherase.Sector = FLASH_SECTOR_3;
		flasherase.NbSectors= 5;
		flasherase.VoltageRange= FLASH_VOLTAGE_RANGE_3;
		flasherase.TypeErase= FLASH_TYPEERASE_SECTORS;
		if (HAL_FLASHEx_Erase(&flasherase, &sectorerror)!= HAL_OK ||sectorerror != 0xffffffff)
			{stat=ERASE_FAIL; }

		HAL_FLASH_Lock();
return stat;
}
