/*
 * isotp_can.c
 *
 *  Created on: 27 nov. 2026
 *      Author: asus
 */


#include "uds_can/isotp.h"
#include "mcp2515/MCP2515.h"
#include "main.h"
#include <string.h>

/* Called automatically by isotp-c whenever it needs to transmit an 8-byte CAN frame */
int isotp_user_send_can(const uint32_t arbitration_id, const uint8_t* data, const uint8_t size)
{
    can_frame tx;
    tx.can_id  = arbitration_id; // 0x7E8
    tx.can_dlc = size;
    memcpy(tx.data, data, size);

    if (MCP_Send(&tx) == ERROR_OK)
    {
        return ISOTP_RET_OK;
    }
    return ISOTP_RET_ERROR;
}

/* Called automatically by isotp-c to track Flow Control timeouts */
uint32_t isotp_user_get_ms(void)
{
    return HAL_GetTick();
}

/* Optional debug output (left empty so it compiles cleanly) */
void isotp_user_debug(const char* message, ...)
{
    (void)message;
}
