# STM32F401 Secure CAN UDS OTA Bootloader

A custom, cryptographically authenticated Over-The-Air (OTA) bootloader for the **STM32F401** microcontroller over **CAN bus**. It implements **ISO 14229 (UDS)** over **ISO 15765-2 (ISO-TP)** using an **MCP2515** SPI-to-CAN controller, verifies firmware authenticity via **ECDSA P-256 + SHA-256** (`X-CUBE-CRYPTOLIB`), and uses an **ESP32** as the UDS host/tester.

---

## Key Features

- **ISO-TP & UDS Protocol Stack:** Full multi-frame ISO-TP segmentation/reassembly (`0x7E0` RX / `0x7E8` TX) supporting standard UDS flashing services:
  - `0x10 0x02` — Diagnostic Session Control (Programming Session)
  - `0x31 0x01 0xFF 0x00` — Routine Control (Erase Application Flash Sectors)
  - `0x34` — Request Download (Address & Payload Size Validation)
  - `0x36` — Transfer Data (Block Sequence Tracking & 4-Byte Word Flash Programming)
  - `0x37` — Request Transfer Exit (In-Place Cryptographic Verification & Header Commit)
  - `0x11 0x01` — ECU Reset
- **Cryptographic Firmware Authentication (`X-CUBE-CRYPTOLIB` v4.x):**
  - Computes in-place **SHA-256** over the flashed application binary and verifies a 64-byte raw `(R || S)` **ECDSA P-256** signature before writing the application header or jumping to user code.
  - Double fault-injection check (`rv` + `fault_check`) on signature verification.
- **Python Firmware Signing Toolchain:**
  - Signs compiled `.bin` images using ECDSA P-256 (`cryptography` library), appends the 64-byte signature, and auto-generates a C header (`ota_app.h`) for the ESP32 host along with the C `PUBLIC_KEY[64]` array for the bootloader.
- **Persistent OTA Signaling & Watchdog Safety:**
  - Uses STM32 RTC Backup Registers (`RTC_BKP_DR1`) to trigger bootloader entry across resets.
  - Manages Independent Watchdog (`IWDG`) refreshes during flash erase/write and cryptographic verification.
- **Clean Cortex-M4F Application Handover:**
  - Validates magic identifier, firmware size, stack pointer range, reset handler address, and ECDSA signature on every boot.
  - De-initializes HAL/peripherals, stops `SysTick`, clears NVIC pending bits, relocates `SCB->VTOR` to `0x08010000`, and switches `MSP` + branches via register assembly.

---

## Flash Memory Map (STM32F401)

| Region | Start Address | Sectors | Size | Description |
| :--- | :--- | :--- | :--- | :--- |
| **Bootloader** | `0x08000000` | Sectors 0–2 | 48 KB | UDS/ISO-TP stack, MCP2515 driver, `X-CUBE-CRYPTOLIB` |
| **App Header** | `0x0800C000` | Sector 3 | 16 KB | Magic ID, firmware size, CRC-32, version, 64B ECDSA signature |
| **Application** | `0x08010000` | Sectors 4–7 | 448 KB | Relocated user firmware (`VECT_TAB_OFFSET = 0x10000`) |

---

## Hardware Architecture

- **Target MCU:** STM32F401 (Cortex-M4F)
- **CAN Transceiver / Controller:** MCP2515 (SPI1) on both STM32 and ESP32 nodes
- **UDS Host / Tester:** ESP32 flashing signed firmware images over CAN (`500 kbps` / `125 kbps`)

---

## OTA Workflow

1. **Build & Sign:** Compile the target application linked at `0x08010000` (`VECT_TAB_OFFSET = 0x10000`) and run `private_key.py` to generate the signed binary (`ota_app.h`).
2. **Enter Bootloader:** STM32 enters UDS mode either on missing/invalid application header or when `OTA_FLAG` is set in `RTC_BKP_DR1`.
3. **Erase & Stream:** ESP32 initiates `0x10 0x02`, erases Sectors 3–7 via `0x31`, negotiates download via `0x34`, and streams firmware + signature blocks via `0x36`.
4. **Verify & Boot:** On `0x37`, STM32 verifies the ECDSA P-256 signature in Flash, writes the validated metadata header to `0x0800C000`, resets, and jumps to `0x08010000`.
