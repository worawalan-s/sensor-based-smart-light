# ESP32-S3 Wi-Fi & NETPIE Cloud Bridge (Issue #14)

Firmware for the **ESP32-S3-N16R8** acting as a non-blocking UART-to-NETPIE bridge for the **NUCLEO-F411RE** lighting controller.

## 1. Wiring (3.3 V UART + Common Ground)

| ESP32-S3-N16R8 Pin | NUCLEO-F411RE Pin | Signal | Notes |
| :--- | :--- | :--- | :--- |
| `GPIO 16` (`Serial1 RX`) | `PA9` (`D8`, `USART1_TX`) | `115200 8N1` | Receives `STAT,...` and `ACK,...` lines from STM32 |
| `GPIO 17` (`Serial1 TX`) | `PA10` (`D2`, `USART1_RX`) | `115200 8N1` | Sends `CMD,PING` and `CMD,OV,*` lines to STM32 |
| `GND` | `GND` | Common Ground | Power each board via its own USB cable |

## 2. Arduino IDE Setup

1. Install **esp32** board support (Espressif Systems) in Arduino IDE Boards Manager and select **ESP32S3 Dev Module**.
2. Install **PubSubClient** (by Nick O'Leary) via Library Manager.
3. Copy `secrets.example.h` to `secrets.h` inside `esp32_netpie_bridge/` and enter your Wi-Fi SSID/password and NETPIE 2020 `Client ID`, `Token`, and `Secret` (`secrets.h` is git-ignored).
4. Open `esp32_netpie_bridge.ino`, compile, and upload to the ESP32-S3.

## 3. NETPIE 2020 Contract (for Issue #15 Freeboard)

- **Telemetry Publish (`@shadow/data/update`):**
  Published immediately on state/lamp/override/dark/ir change, or at most every `1000 ms` (`BRIDGE_PUBLISH_INTERVAL_MS`):
  ```json
  {"data":{"state":"LIGHT_ON","ldr":345,"dark":1,"ir":1,"hold":15,"lamp":1,"ov":"AUTO"}}
  ```
- **Remote Override Subscribe (`@msg/override`):**
  Accepts `AUTO`, `ON`, or `OFF` (and `CMD,OV,AUTO` / `CMD,OV,ON` / `CMD,OV,OFF`), forwarding `CMD,OV,AUTO`, `CMD,OV,ON`, or `CMD,OV,OFF` to STM32 over `Serial1`.
- **Keepalive & Fail-Safe:**
  - Sends `CMD,PING` every `2000 ms` (`BRIDGE_PING_INTERVAL_MS`) regardless of Wi-Fi/NETPIE status so local UART health stays observable without blocking.
  - When Wi-Fi or NETPIE MQTT disconnects (`connected -> disconnected`), immediately sends `CMD,OV,AUTO` so STM32 returns to local sensor control.
