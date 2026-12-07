#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>

#include "bridge_protocol.h"
#include "secrets.h"

// NUCLEO PA9 (USART1 TX) -> ESP32-S3 GPIO16 (Serial1 RX)
// NUCLEO PA10 (USART1 RX) <- ESP32-S3 GPIO17 (Serial1 TX)
static constexpr int STM32_RX_PIN = 16;
static constexpr int STM32_TX_PIN = 17;

static constexpr uint32_t WIFI_RETRY_INTERVAL_MS = 10000U;
static constexpr uint32_t MQTT_RETRY_INTERVAL_MS = 5000U;

static constexpr const char *NETPIE_SHADOW_UPDATE_TOPIC = "@shadow/data/update";
static constexpr const char *NETPIE_OVERRIDE_TOPIC = "@msg/override";

static WiFiClient g_wifi_client;
static PubSubClient g_mqtt_client(g_wifi_client);

static char g_usb_line[32];
static size_t g_usb_line_len = 0;
static char g_stm32_line[160];
static size_t g_stm32_line_len = 0;

static BridgeLinkState g_link_state = {false};
static BridgeTelemetry g_last_published = {};
static bool g_has_published = false;

static uint32_t g_last_ping_ms = 0;
static uint32_t g_last_publish_ms = 0;
static uint32_t g_last_wifi_attempt_ms = 0;
static uint32_t g_last_mqtt_attempt_ms = 0;

static void sendStm32Command(const char *command) {
  Serial1.print(command);
  Serial1.write('\n');
  Serial.print("TX> ");
  Serial.println(command);
}

static void onMqttMessage(char *topic, byte *payload, unsigned int length) {
  if (strcmp(topic, NETPIE_OVERRIDE_TOPIC) != 0) {
    return;
  }

  char buf[32];
  size_t copy_len = (length < sizeof(buf) - 1U) ? length : (sizeof(buf) - 1U);
  if (copy_len > 0U) {
    memcpy(buf, payload, copy_len);
  }
  buf[copy_len] = '\0';

  const char *cmd = nullptr;
  if (Bridge_MapOverridePayloadToCmd(buf, &cmd)) {
    Serial.print("NETPIE> override=");
    Serial.println(buf);
    sendStm32Command(cmd);
  } else {
    Serial.print("NETPIE> ignored invalid override payload: ");
    Serial.println(buf);
  }
}

static void maintainCloudConnections(uint32_t now_ms) {
  if (WiFi.status() != WL_CONNECTED) {
    if ((now_ms - g_last_wifi_attempt_ms) >= WIFI_RETRY_INTERVAL_MS) {
      g_last_wifi_attempt_ms = now_ms;
      Serial.println("WiFi> connecting...");
      WiFi.disconnect(false, false);
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;
  }

  if (!g_mqtt_client.connected()) {
    if ((now_ms - g_last_mqtt_attempt_ms) >= MQTT_RETRY_INTERVAL_MS) {
      g_last_mqtt_attempt_ms = now_ms;
      Serial.println("NETPIE> connecting MQTT...");
      if (g_mqtt_client.connect(NETPIE_CLIENT_ID, NETPIE_TOKEN,
                                NETPIE_SECRET)) {
        Serial.println("NETPIE> connected");
        g_mqtt_client.subscribe(NETPIE_OVERRIDE_TOPIC);
        g_has_published = false;
      } else {
        Serial.print("NETPIE> MQTT connect failed rc=");
        Serial.println(g_mqtt_client.state());
      }
    }
    return;
  }

  g_mqtt_client.loop();
}

static void handleStm32Line(const char *line, uint32_t now_ms,
                            bool cloud_connected) {
  Serial.print("STM32> ");
  Serial.println(line);

  if (strncmp(line, "STAT,", 5U) != 0) {
    return;
  }

  BridgeTelemetry telemetry;
  if (!Bridge_ParseStatLine(line, &telemetry)) {
    Serial.println("Bridge> ignored malformed STAT line");
    return;
  }

  if (!cloud_connected) {
    return;
  }

  if (!Bridge_ShouldPublishTelemetry(g_has_published, &g_last_published,
                                     &telemetry, now_ms, g_last_publish_ms,
                                     BRIDGE_PUBLISH_INTERVAL_MS)) {
    return;
  }

  char json[160];
  if (!Bridge_FormatShadowJson(&telemetry, json, sizeof(json))) {
    return;
  }

  if (g_mqtt_client.publish(NETPIE_SHADOW_UPDATE_TOPIC, json)) {
    g_last_published = telemetry;
    g_has_published = true;
    g_last_publish_ms = now_ms;
  } else {
    Serial.println("NETPIE> shadow publish failed");
  }
}

static void handleUsbDebugLine(const char *line) {
  const char *cmd = nullptr;
  if (strcmp(line, "PING") == 0) {
    sendStm32Command("CMD,PING");
  } else if (Bridge_MapOverridePayloadToCmd(line, &cmd)) {
    sendStm32Command(cmd);
  } else {
    Serial.println("Use: ON, OFF, AUTO, or PING");
  }
}

static void readSerialLines(Stream &stream, char *buffer, size_t capacity,
                            size_t &length, bool from_usb, uint32_t now_ms,
                            bool cloud_connected) {
  while (stream.available() > 0) {
    char c = static_cast<char>(stream.read());
    if (c == '\r') {
      continue;
    }
    if (c == '\n') {
      buffer[length] = '\0';
      if (length > 0U) {
        if (from_usb) {
          handleUsbDebugLine(buffer);
        } else {
          handleStm32Line(buffer, now_ms, cloud_connected);
        }
      }
      length = 0U;
    } else if (length + 1U < capacity) {
      buffer[length++] = c;
    } else {
      length = 0U;  // Discard an overlong line.
    }
  }
}

void setup() {
  Serial.begin(BRIDGE_UART_BAUD);
  Serial1.begin(BRIDGE_UART_BAUD, SERIAL_8N1, STM32_RX_PIN, STM32_TX_PIN);
  delay(500);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  g_mqtt_client.setServer(NETPIE_HOST, NETPIE_PORT);
  g_mqtt_client.setBufferSize(256);
  g_mqtt_client.setCallback(onMqttMessage);

  uint32_t now = millis();
  g_last_ping_ms = now;
  g_last_wifi_attempt_ms = now - WIFI_RETRY_INTERVAL_MS;
  g_last_mqtt_attempt_ms = now - MQTT_RETRY_INTERVAL_MS;

  Serial.println("ESP32-S3 NETPIE Cloud bridge ready");
  Serial.println("Debug commands: ON, OFF, AUTO, or PING");
}

void loop() {
  uint32_t now = millis();

  maintainCloudConnections(now);

  bool cloud_connected =
      (WiFi.status() == WL_CONNECTED) && g_mqtt_client.connected();
  bool send_auto = false;
  Bridge_EvaluateFailSafe(&g_link_state, cloud_connected, &send_auto);
  if (send_auto) {
    Serial.println("Fail-safe> cloud disconnected; sending CMD,OV,AUTO");
    sendStm32Command("CMD,OV,AUTO");
  }

  if (Bridge_ShouldSendPing(now, g_last_ping_ms, BRIDGE_PING_INTERVAL_MS)) {
    g_last_ping_ms = now;
    sendStm32Command("CMD,PING");
  }

  readSerialLines(Serial, g_usb_line, sizeof(g_usb_line), g_usb_line_len, true,
                  now, cloud_connected);
  readSerialLines(Serial1, g_stm32_line, sizeof(g_stm32_line),
                  g_stm32_line_len, false, now, cloud_connected);
}
