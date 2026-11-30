# Add ESP32-S3-N16R8 as Wi-Fi/IoT Bridge over UART

To add network connectivity (telemetry and remote override) without replacing the course-mandated `NUCLEO-F411RE` FSM controller, we pair an `ESP32-S3-N16R8` with the `STM32F411RE` as a dedicated Wi-Fi/IoT bridge rather than migrating the whole system onto the ESP32. The two 3.3V boards communicate via a non-blocking 115200 bps line-based ASCII protocol over `USART1` (`PA9`/`PA10` on STM32) ↔ `Serial1` (`GPIO 16`/`GPIO 17` on ESP32-S3, avoiding Octal PSRAM pins `GPIO 35–37`), leaving `USART2` free for ST-LINK debugging and avoiding SPI/I2C complexity.

## Open Topics for Team Discussion

- Web dashboard hosting and communication transport (e.g., GitHub Pages integration)
- UART ASCII protocol specification (telemetry and command format)
- Remote Override behavior and interaction with the STM32 FSM
- Fail-safe behavior when Wi-Fi or the ESP32-S3 bridge is disconnected
- Team task ownership and timeline relative to the core STM32 plan (`#1–#9`)
