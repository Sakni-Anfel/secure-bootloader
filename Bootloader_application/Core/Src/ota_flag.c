/*
 * ota_flag.c
 *
 *  Created on: 23 nov. 2026
 *      Author: asus
 */


#include "ota_flag.h"
#include "main.h"
void write_backup(){

	__HAL_RCC_PWR_CLK_ENABLE();
	HAL_PWR_EnableBkUpAccess();
	HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, OTA_FLAG);
	HAL_PWR_DisableBkUpAccess();

}
