/*
 * flag_ota.c
 *
 *  Created on: 23 nov. 2026
 *      Author: asus
 */
#include <uds_can/flag_uds_can.h>
static IsoTpLink g_isotp_link;
static uint8_t   isotp_send_buf[512];
static uint8_t   isotp_recv_buf[512];



void clear_flag_can_uds(void){

	__HAL_RCC_PWR_CLK_ENABLE();
	HAL_PWR_EnableBkUpAccess();
	HAL_RTCEx_BKUPWrite(&hrtc, RTC_BKP_DR1, OTA_FLAG_RESET);
	HAL_PWR_DisableBkUpAccess();

}
uint32_t read_flag_can_uds(void){
	__HAL_RCC_PWR_CLK_ENABLE();
	HAL_PWR_EnableBkUpAccess();
uint32_t read_magic = HAL_RTCEx_BKUPRead(&hrtc, RTC_BKP_DR1);
HAL_PWR_DisableBkUpAccess();
return read_magic;
}
static void MX_IWDG_Init(void)
{
  hiwdg.Instance = IWDG;
  hiwdg.Init.Prescaler = IWDG_PRESCALER_128;
  hiwdg.Init.Reload = 4095;
  if (HAL_IWDG_Init(&hiwdg) != HAL_OK)
  {
    Error_Handler();
  }

}
void update_program_can_uds(void)
{
    uint32_t test_ota_flag = read_flag_can_uds();

    if (test_ota_flag == OTA_FLAG || application_validation() != BOOTLOADER_OK)
    {clear_flag_can_uds();
        MCP_Init(MCP_MODE_NORMAL);
        isotp_init_link(&g_isotp_link,
                        UDS_TX_CAN_ID,
                        isotp_send_buf, sizeof(isotp_send_buf),
                        isotp_recv_buf, sizeof(isotp_recv_buf));
        Uds_Init();

        can_frame rx;
        uint8_t   uds_req[512];
        uint16_t  uds_req_len = 0;

        while (1)
        {
            HAL_IWDG_Refresh(&hiwdg);

            if (MCP_Receive(&rx) == ERROR_OK)
            {
                if (rx.can_id == UDS_RX_CAN_ID)
                {
                    isotp_on_can_message(&g_isotp_link, rx.data, rx.can_dlc);
                }
            }

            isotp_poll(&g_isotp_link);

            if (isotp_receive(&g_isotp_link, uds_req, sizeof(uds_req), &uds_req_len) == ISOTP_RET_OK)
            {
                Uds_HandleRequest(&g_isotp_link, uds_req, uds_req_len);
            }
        }
    }
    else
    {
        JumpToApplication();
    }
}
