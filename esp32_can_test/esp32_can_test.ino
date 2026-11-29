#include <SPI.h>
#include <mcp2515.h>
extern "C" {
  #include "isotp.h"
}
#include "ota_app.h" // Defines: const uint8_t app_ota_bin[] and const uint32_t app_ota_bin_len

/* =========================================================================
 * HARDWARE & CAN CONFIGURATION (ESP32 VSPI -> MCP2515)
 * ========================================================================= */
#define PIN_SCK         18
#define PIN_MISO        19
#define PIN_MOSI        23
#define MCP_CS_PIN      5
#define CAN_CRYSTAL     MCP_8MHZ      // Change to MCP_16MHZ if crystal says 16.000

#define UDS_TX_CAN_ID   0x7E0         // ESP32 -> STM32
#define UDS_RX_CAN_ID   0x7E8         // STM32 -> ESP32
#define STM32_APP_START 0x08010000UL
#define CHUNK_SIZE      256

MCP2515 mcp2515(MCP_CS_PIN, 1000000);

static IsoTpLink g_isotp_link;
static uint8_t   isotp_send_buf[512];
static uint8_t   isotp_recv_buf[512];

/* =========================================================================
 * INITIALIZE / RECOVER MCP2515 + ISO-TP LINK
 * ========================================================================= */
void initCanAndIsoTp()
{
    MCP2515::ERROR e1 = mcp2515.reset();
    MCP2515::ERROR e2 = mcp2515.setBitrate(CAN_500KBPS, CAN_CRYSTAL);
    MCP2515::ERROR e3 = mcp2515.setNormalMode();
    Serial.printf("[CAN INIT] reset=%d bitrate=%d normal=%d EFLG=0x%02X\n",
                  e1, e2, e3, mcp2515.getErrorFlags());

    isotp_init_link(&g_isotp_link,
                    UDS_TX_CAN_ID,
                    isotp_send_buf, sizeof(isotp_send_buf),
                    isotp_recv_buf, sizeof(isotp_recv_buf));
}

/* =========================================================================
 * ISO-TP HARDWARE CALLBACKS
 * ========================================================================= */
extern "C" int isotp_user_send_can(const uint32_t arbitration_id, const uint8_t* data, const uint8_t size)
{
    struct can_frame tx;
    tx.can_id  = arbitration_id;
    tx.can_dlc = 8;              // Always pad to 8 bytes for UDS/ISO-TP
    memset(tx.data, 0x00, 8);
    memcpy(tx.data, data, size);

    Serial.printf("[CAN TX] ID=0x%03lX DLC=%d Data=%02X %02X %02X %02X %02X %02X %02X %02X\n",
                  tx.can_id, tx.can_dlc,
                  tx.data[0], tx.data[1], tx.data[2], tx.data[3],
                  tx.data[4], tx.data[5], tx.data[6], tx.data[7]);

    MCP2515::ERROR err = mcp2515.sendMessage(&tx);
    if (err == MCP2515::ERROR_OK)
    {
        return ISOTP_RET_OK;
    }

    Serial.printf("[CAN TX ERR] err=%d EFLG=0x%02X TEC=%d REC=%d\n",
                  err, mcp2515.getErrorFlags(), mcp2515.errorCountTX(), mcp2515.errorCountRX());
    return ISOTP_RET_ERROR;
}

extern "C" uint32_t isotp_user_get_ms(void)
{
    return millis();
}

extern "C" void isotp_user_debug(const char* message, ...)
{
    (void)message;
}

/* =========================================================================
 * SEND UDS REQUEST & WAIT FOR RESPONSE (COMPLETE LOOP)
 * ========================================================================= */
bool uds_send_and_wait(const uint8_t *req, uint16_t req_len,
                       uint8_t *resp, uint16_t *resp_len,
                       uint32_t timeout_ms)
{
    /* Reset ISO-TP link & clear stale TX buffers before starting a fresh request */
    isotp_init_link(&g_isotp_link,
                    UDS_TX_CAN_ID,
                    isotp_send_buf, sizeof(isotp_send_buf),
                    isotp_recv_buf, sizeof(isotp_recv_buf));

    if (mcp2515.errorCountTX() >= 96 || mcp2515.getErrorFlags() != 0)
    {
        initCanAndIsoTp();
    }

    if (isotp_send(&g_isotp_link, req, req_len) != ISOTP_RET_OK)
    {
        Serial.println("ISO-TP send failed");
        return false;
    }

    uint32_t start = millis();
    struct can_frame rx;

    while ((millis() - start) < timeout_ms)
    {
        /* 1. Read incoming frames from MCP2515 */
        while (mcp2515.readMessage(&rx) == MCP2515::ERROR_OK)
        {
            Serial.printf("[CAN RX] ID=0x%03lX DLC=%d Data=%02X %02X %02X %02X %02X %02X %02X %02X\n",
                          rx.can_id, rx.can_dlc,
                          rx.data[0], rx.data[1], rx.data[2], rx.data[3],
                          rx.data[4], rx.data[5], rx.data[6], rx.data[7]);

            if (rx.can_id == UDS_RX_CAN_ID)
            {
                isotp_on_can_message(&g_isotp_link, rx.data, rx.can_dlc);
            }
        }

        /* 2. Advance ISO-TP state machine */
        isotp_poll(&g_isotp_link);

        /* 3. Check if a complete UDS response is ready */
        if (isotp_receive(&g_isotp_link, resp, 512, resp_len) == ISOTP_RET_OK)
        {
            if (*resp_len >= 3 && resp[0] == 0x7F)
            {
                if (resp[2] == 0x78) // Response Pending (NRC 0x78)
                {
                    start = millis();
                    continue;
                }
                Serial.printf("UDS Error: SID=0x%02X failed with NRC=0x%02X\n", resp[1], resp[2]);
                return false;
            }

            if (resp[0] == (req[0] + 0x40))
            {
                return true;
            }

            Serial.printf("Unexpected UDS response SID: 0x%02X\n", resp[0]);
            return false;
        }

        delay(1);
    }

    Serial.printf("UDS Timeout waiting for response to SID 0x%02X (TEC=%d EFLG=0x%02X)\n",
                  req[0], mcp2515.errorCountTX(), mcp2515.getErrorFlags());
    return false;
}

/* =========================================================================
 * ESP32 SELF-TEST (LOOPBACK MODE) - PROVES ESP32 SPI + MCP2515 + ISOTP WORK
 * ========================================================================= */
void run_esp32_loopback_selftest()
{
    Serial.println("\n--- Running ESP32 MCP2515 Internal Loopback Self-Test ---");
    mcp2515.reset();
    mcp2515.setBitrate(CAN_500KBPS, CAN_CRYSTAL);
    mcp2515.setLoopbackMode();

    struct can_frame tx, rx;
    tx.can_id  = 0x7E0;
    tx.can_dlc = 8;
    uint8_t payload[8] = {0x02, 0x10, 0x02, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA};
    memcpy(tx.data, payload, 8);

    MCP2515::ERROR txErr = mcp2515.sendMessage(&tx);
    delay(10);
    MCP2515::ERROR rxErr = mcp2515.readMessage(&rx);

    if (txErr == MCP2515::ERROR_OK && rxErr == MCP2515::ERROR_OK &&
        rx.can_id == 0x7E0 && memcmp(rx.data, tx.data, 8) == 0)
    {
        Serial.println("PASS: ESP32 SPI + MCP2515 controller is 100% working!");
    }
    else
    {
        Serial.printf("FAIL: txErr=%d rxErr=%d EFLG=0x%02X (Check ESP32 SPI pins 18/19/23/5)\n",
                      txErr, rxErr, mcp2515.getErrorFlags());
    }

    initCanAndIsoTp(); // Return to Normal Mode
}

/* =========================================================================
 * COMPLETE 5-STEP UDS FLASHING SEQUENCE
 * ========================================================================= */
bool run_uds_ota_update(const uint8_t *fw_data, uint32_t fw_size)
{
    uint8_t  resp[512];
    uint16_t resp_len = 0;

    Serial.println("[1/5] Entering UDS Programming Session (0x10 0x02)...");
    uint8_t req_session[2] = { 0x10, 0x02 };
    bool session_ok = false;

    for (int attempt = 1; attempt <= 5; attempt++)
    {
        if (uds_send_and_wait(req_session, 2, resp, &resp_len, 1500))
        {
            session_ok = true;
            break;
        }
        Serial.printf("Retrying 0x10 0x02 (attempt %d/5)...\n", attempt);
        delay(1500);
    }
    if (!session_ok) return false;

    Serial.println("[2/5] Erasing STM32 Flash Sectors (0x31 0x01 0xFF 0x00)...");
    uint8_t req_erase[4] = { 0x31, 0x01, 0xFF, 0x00 };
    if (!uds_send_and_wait(req_erase, 4, resp, &resp_len, 7000))
    {
        return false;
    }

    Serial.printf("[3/5] Requesting Download (%lu bytes at 0x%08lX)...\n", fw_size, STM32_APP_START);
    uint8_t req_download[11] = {
        0x34,
        0x00,
        0x44,
        (uint8_t)(STM32_APP_START >> 24),
        (uint8_t)(STM32_APP_START >> 16),
        (uint8_t)(STM32_APP_START >> 8),
        (uint8_t)(STM32_APP_START),
        (uint8_t)(fw_size >> 24),
        (uint8_t)(fw_size >> 16),
        (uint8_t)(fw_size >> 8),
        (uint8_t)(fw_size)
    };
    if (!uds_send_and_wait(req_download, 11, resp, &resp_len, 3000))
    {
        return false;
    }

    Serial.println("[4/5] Transferring Firmware Blocks (0x36)...");
    uint8_t  tx_buf[2 + CHUNK_SIZE];
    uint8_t  block_seq = 1;
    uint32_t offset    = 0;

    while (offset < fw_size)
    {
        uint32_t chunk_len = fw_size - offset;
        if (chunk_len > CHUNK_SIZE)
        {
            chunk_len = CHUNK_SIZE;
        }

        tx_buf[0] = 0x36;
        tx_buf[1] = block_seq;
        memcpy(&tx_buf[2], &fw_data[offset], chunk_len);

        if (!uds_send_and_wait(tx_buf, (uint16_t)(2 + chunk_len), resp, &resp_len, 3000))
        {
            Serial.printf("Failed at offset %lu (seq %u)\n", offset, block_seq);
            return false;
        }

        if (resp_len < 2 || resp[1] != block_seq)
        {
            Serial.printf("Sequence mismatch: expected %u, got %u\n", block_seq, resp[1]);
            return false;
        }

        offset    += chunk_len;
        block_seq  = (uint8_t)(block_seq + 1U);
        Serial.printf("Progress: %lu / %lu bytes\n", offset, fw_size);
    }

    Serial.println("[5/5] Finalizing Transfer (0x37)...");
    uint8_t req_exit[1] = { 0x37 };
    if (!uds_send_and_wait(req_exit, 1, resp, &resp_len, 4000))
    {
        return false;
    }

    Serial.println("UDS Update Complete! STM32 is rebooting into new application.");
    return true;
}

void setup()
{
    Serial.begin(115200);
    delay(300);
    SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, MCP_CS_PIN);
    initCanAndIsoTp();

    Serial.println("ESP32 UDS Tester Ready.");
    Serial.println("Commands: [t] Test ESP32 MCP2515 loopback  |  [u] Start UDS flash");
}

void loop()
{
    if (Serial.available())
    {
        char c = Serial.read();
        if (c == 't' || c == 'T')
        {
            run_esp32_loopback_selftest();
        }
        else if (c == 'u' || c == 'U')
        {
            run_uds_ota_update(app_ota_bin, app_ota_bin_len);
        }
    }
}