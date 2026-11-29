/*
 * boot_protocol.c
 *
 *  Created on: 20 nov. 2026
 *      Author: asus
 */


#include <uds_can/boot_protocol_can_uds.h>

app_header header_can_uds;

volatile uint8_t frame_flag_can_uds;

uint16_t expected_seq_can_uds;
	uint32_t program_size_can_uds;
	uint32_t image_crc_can_uds;
 can_frame frame;           /* last CAN frame read from the MCP2515 */

static UdsState_t uds_state        = UDS_STATE_IDLE;
static uint8_t    expected_seq     = 1;
static uint8_t    last_valid_seq   = 0;
static uint32_t   bytes_received   = 0;



static void send_negative_response(IsoTpLink *link, uint8_t sid, uint8_t nrc)
{
    uint8_t err[3];
    err[0] = 0x7FU;
    err[1] = sid;
    err[2] = nrc;
    isotp_send(link, err, 3);
}

uint8_t Verify_Received_App(uint32_t total_received_bytes)
{
    if ((total_received_bytes <= ECDSA_SIG_SIZE) ||
        (total_received_bytes > APP_MAX_SIZE))
    {
        return 0U;
    }

    uint32_t code_size = total_received_bytes - ECDSA_SIG_SIZE;
    const uint8_t *sig_ptr = (const uint8_t *)(APP_START + code_size);

    return Boot_VerifySignature(APP_START, code_size, sig_ptr);
}



void Uds_Init(void)
{
    uds_state        = UDS_STATE_IDLE;
    expected_seq     = 1;
    last_valid_seq   = 0;
    bytes_received   = 0;
    program_size_can_uds = 0;
}

void Uds_HandleRequest(IsoTpLink *link, const uint8_t *req, uint16_t len)
{
    if (len == 0)
    {
        return;
    }

    uint8_t sid = req[0];

    switch (sid)
    {

        case UDS_SID_SESSION_CTRL:
        {
            if (len != 2 || req[1] != 0x02U)
            {
                send_negative_response(link, sid, UDS_NRC_SUBFUNC_NOT_SUPP);
                return;
            }

            uds_state = UDS_STATE_PROGRAMMING;

            uint8_t resp[2] = { 0x50U, 0x02U }; // 0x10 + 0x40 = 0x50
            isotp_send(link, resp, 2);
            break;
        }


        case UDS_SID_ROUTINE_CTRL:
        {
            if (uds_state != UDS_STATE_PROGRAMMING)
            {
                send_negative_response(link, sid, UDS_NRC_SEQUENCE_ERROR);
                return;
            }

            if (len != 4 || req[1] != 0x01U || req[2] != 0xFFU || req[3] != 0x00U)
            {
                send_negative_response(link, sid, UDS_NRC_OUT_OF_RANGE);
                return;
            }

            if (erase_flash_can_uds() != ERASE_OK)
            {
                send_negative_response(link, sid, UDS_NRC_PROGRAMMING_FAIL);
                return;
            }

            uds_state = UDS_STATE_ERASED;

            uint8_t resp[4] = { 0x71U, 0x01U, 0xFFU, 0x00U }; // 0x31 + 0x40 = 0x71
            isotp_send(link, resp, 4);
            break;
        }


        case UDS_SID_REQ_DOWNLOAD:
        {
            if (uds_state != UDS_STATE_ERASED)
            {
                send_negative_response(link, sid, UDS_NRC_SEQUENCE_ERROR);
                return;
            }

            if (len != 11 || req[1] != 0x00U || req[2] != 0x44U)
            {
                send_negative_response(link, sid, UDS_NRC_INVALID_LENGTH);
                return;
            }

            /* Unpack 4-byte target address (big-endian) */
            uint32_t target_addr = ((uint32_t)req[3] << 24) |
                                   ((uint32_t)req[4] << 16) |
                                   ((uint32_t)req[5] << 8)  |
                                    (uint32_t)req[6];

            /* Unpack 4-byte firmware size (big-endian) */
            program_size_can_uds = ((uint32_t)req[7]  << 24) | ((uint32_t)req[8]  << 16 )| ((uint32_t)req[9]  << 8)  | (uint32_t)req[10];

            if (target_addr != APP_START || program_size_can_uds == 0 || program_size_can_uds > APP_MAX_SIZE)
            {
                send_negative_response(link, sid, UDS_NRC_OUT_OF_RANGE);
                return;
            }

            expected_seq   = 1;
            last_valid_seq = 0;
            bytes_received = 0;
            uds_state      = UDS_STATE_DOWNLOADING;
/* Reply 0x74 + format 0x20 + max block length 0x0102 (258 bytes) */
            uint8_t resp[4] = { 0x74U, 0x20U, 0x01U, 0x02U };
            isotp_send(link, resp, 4);
            break;
        }

        case UDS_SID_TRANSFER_DATA:
        {
            if (uds_state != UDS_STATE_DOWNLOADING)
            {
                send_negative_response(link, sid, UDS_NRC_SEQUENCE_ERROR);
                return;
            }

            if (len < 3)
            {
                send_negative_response(link, sid, UDS_NRC_INVALID_LENGTH);
                return;
            }

            uint8_t  rx_seq   = req[1];
            uint32_t data_len = (uint32_t)(len - 2);

            if (rx_seq == expected_seq)
            {
                if ((bytes_received + data_len) > program_size_can_uds)
                {
                    send_negative_response(link, sid, UDS_NRC_OUT_OF_RANGE);
                    return;
                }

                if (write_to_flash_can_uds(APP_START + bytes_received, &req[2], data_len) != PROGRAM_OK)
                {
                    send_negative_response(link, sid, UDS_NRC_PROGRAMMING_FAIL);
                    return;
                }

                bytes_received += data_len;
                last_valid_seq  = rx_seq;
                expected_seq    = (uint8_t)(expected_seq + 1U); // Wraps 255 -> 0 automatically

                uint8_t resp[2] = { 0x76U, rx_seq }; // 0x36 + 0x40 = 0x76
                isotp_send(link, resp, 2);
            }
            else if (bytes_received > 0 && rx_seq == last_valid_seq)
            {
                /* ESP32 retried the same block — re-send ACK without re-writing flash */
                uint8_t resp[2] = { 0x76U, rx_seq };
                isotp_send(link, resp, 2);
            }
            else
            {
                send_negative_response(link, sid, UDS_NRC_WRONG_SEQ_COUNTER);
            }
            break;
        }


        case UDS_SID_TRANSFER_EXIT:
        {
            if (uds_state != UDS_STATE_DOWNLOADING || bytes_received != program_size_can_uds)
            {
                send_negative_response(link, sid, UDS_NRC_SEQUENCE_ERROR);
                return;
            }
            uint32_t code_size = program_size_can_uds - ECDSA_SIG_SIZE;

  const uint8_t *sig_in_flash = (const uint8_t *)(APP_START + code_size);
  if (Boot_VerifySignature(APP_START, code_size, sig_in_flash) != 1U)
              {
                  uds_state = UDS_STATE_IDLE;
                  send_negative_response(link, sid, UDS_NRC_PROGRAMMING_FAIL);
                  return;
              }
  memset(&header_can_uds, 0, sizeof(header_can_uds));
  /* Fill and write your existing application header */
  header_can_uds.identifier = IDENTIFIER;
  header_can_uds.size       = code_size;
  header_can_uds.crc        = crc32((const uint8_t *)APP_START, code_size);
  header_can_uds.ota_flag   = 0;
  header_can_uds.version    = 0;
            memcpy(header_can_uds.signature, sig_in_flash, ECDSA_SIG_SIZE);
            if (write_to_flash_can_uds(APP_HEADER_START, (const uint8_t *)&header_can_uds, sizeof(header_can_uds)) != PROGRAM_OK)
            {
                send_negative_response(link, sid, UDS_NRC_PROGRAMMING_FAIL);
                return;
            }

            uds_state = UDS_STATE_IDLE;

            uint8_t resp[1] = { 0x77U }; // 0x37 + 0x40 = 0x77
            isotp_send(link, resp, 1);

            /* Flush the 0x77 reply out over CAN before resetting */
            for (int i = 0; i < 20; i++)
            {
                isotp_poll(link);
                HAL_Delay(1);
            }

            clear_flag_can_uds();
            NVIC_SystemReset();
            break;
        }


        case UDS_SID_ECU_RESET:
        {
            if (len != 2 || req[1] != 0x01U)
            {
                send_negative_response(link, sid, UDS_NRC_SUBFUNC_NOT_SUPP);
                return;
            }

            uint8_t resp[2] = { 0x51U, 0x01U };
            isotp_send(link, resp, 2);

            for (int i = 0; i < 20; i++)
            {
                isotp_poll(link);
                HAL_Delay(1);
            }

            NVIC_SystemReset();
            break;
        }

        default:
        {
            send_negative_response(link, sid, UDS_NRC_SERVICE_NOT_SUPP);
            break;
        }
    }
}
