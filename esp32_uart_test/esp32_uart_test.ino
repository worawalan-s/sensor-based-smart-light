#include <Arduino.h>

// NUCLEO PA9 (USART1 TX) -> ESP32-S3 GPIO16 (Serial1 RX)
// NUCLEO PA10 (USART1 RX) <- ESP32-S3 GPIO17 (Serial1 TX)
static constexpr int STM32_RX_PIN = 16;
static constexpr int STM32_TX_PIN = 17;
static constexpr uint32_t UART_BAUD = 115200;
static constexpr uint32_t PING_INTERVAL_MS = 2000;

static char usbLine[32];
static size_t usbLineLength = 0;
static char stm32Line[160];
static size_t stm32LineLength = 0;
static uint32_t lastPingMs = 0;

static void sendCommand(const char *command) {
  Serial1.print(command);
  Serial1.write('\n');
  Serial.print("TX> ");
  Serial.println(command);
}

static void readLines(Stream &stream, char *buffer, size_t capacity,
                      size_t &length, bool fromUsb) {
  while (stream.available() > 0) {
    char c = static_cast<char>(stream.read());
    if (c == '\r') continue;
    if (c == '\n') {
      buffer[length] = '\0';
      if (length > 0) {
        if (fromUsb) {
          if (strcmp(buffer, "ON") == 0) sendCommand("CMD,OV,ON");
          else if (strcmp(buffer, "OFF") == 0) sendCommand("CMD,OV,OFF");
          else if (strcmp(buffer, "AUTO") == 0) sendCommand("CMD,OV,AUTO");
          else if (strcmp(buffer, "PING") == 0) sendCommand("CMD,PING");
          else Serial.println("Use: ON, OFF, AUTO, or PING");
        } else {
          Serial.print("STM32> ");
          Serial.println(buffer);
        }
      }
      length = 0;
    } else if (length + 1 < capacity) {
      buffer[length++] = c;
    } else {
      length = 0;  // Discard an overlong line.
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(UART_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
  delay(500);
  Serial.println("ESP32-S3 <-> STM32 UART test ready");
  Serial.println("Type ON, OFF, AUTO, or PING and press Enter.");
  lastPingMs = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - lastPingMs >= PING_INTERVAL_MS) {
    lastPingMs = now;
    sendCommand("CMD,PING");
  }
  readLines(Serial, usbLine, sizeof(usbLine), usbLineLength, true);
  readLines(Serial1, stm32Line, sizeof(stm32Line), stm32LineLength, false);
}
