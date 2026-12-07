#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bridge_protocol.h"

#define CHECK(condition)                                                        \
  do                                                                            \
  {                                                                             \
    if (!(condition))                                                           \
    {                                                                           \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);     \
      return false;                                                             \
    }                                                                           \
  } while (0)

static bool parse_valid_stat_lines_for_all_states_and_overrides(void)
{
  BridgeTelemetry t;

  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=3175,DARK=0,IR=0,HOLD=0,LAMP=0,OV=AUTO", &t));
  CHECK(strcmp(t.state, "IDLE") == 0);
  CHECK(t.ldr == 3175U);
  CHECK(t.dark == 0U);
  CHECK(t.ir == 0U);
  CHECK(t.hold == 0U);
  CHECK(t.lamp == 0U);
  CHECK(strcmp(t.ov, "AUTO") == 0);

  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=LIGHT_ON,LDR=345,DARK=1,IR=1,HOLD=15,LAMP=1,OV=AUTO\n", &t));
  CHECK(strcmp(t.state, "LIGHT_ON") == 0);
  CHECK(t.ldr == 345U);
  CHECK(t.dark == 1U);
  CHECK(t.ir == 1U);
  CHECK(t.hold == 15U);
  CHECK(t.lamp == 1U);
  CHECK(strcmp(t.ov, "AUTO") == 0);

  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=OPTICAL_SETTLE,LDR=4095,DARK=1,IR=0,HOLD=0,LAMP=0,OV=AUTO\r\n",
      &t));
  CHECK(strcmp(t.state, "OPTICAL_SETTLE") == 0);
  CHECK(t.ldr == 4095U);

  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=REMOTE_OVERRIDE,LDR=0,DARK=0,IR=0,HOLD=0,LAMP=1,OV=ON", &t));
  CHECK(strcmp(t.state, "REMOTE_OVERRIDE") == 0);
  CHECK(t.lamp == 1U);
  CHECK(strcmp(t.ov, "ON") == 0);

  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=REMOTE_OVERRIDE,LDR=200,DARK=1,IR=1,HOLD=0,LAMP=0,OV=OFF",
      &t));
  CHECK(strcmp(t.ov, "OFF") == 0);

  return true;
}

static bool reject_malformed_or_out_of_range_stat_lines(void)
{
  BridgeTelemetry t;

  CHECK(!Bridge_ParseStatLine(NULL, &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=100,DARK=0,IR=0,HOLD=0,LAMP=0,OV=AUTO", NULL));
  CHECK(!Bridge_ParseStatLine("ACK,CMD,PING", &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=UNKNOWN,LDR=100,DARK=0,IR=0,HOLD=0,LAMP=0,OV=AUTO", &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=4096,DARK=0,IR=0,HOLD=0,LAMP=0,OV=AUTO", &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=100,DARK=2,IR=0,HOLD=0,LAMP=0,OV=AUTO", &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=100,DARK=0,IR=2,HOLD=0,LAMP=0,OV=AUTO", &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=100,DARK=0,IR=0,HOLD=0,LAMP=2,OV=AUTO", &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=100,DARK=0,IR=0,HOLD=0,LAMP=0,OV=BAD", &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=100,DARK=0,IR=0,HOLD=0,LAMP=0", &t));
  CHECK(!Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=100,DARK=0,IR=0,HOLD=0,LAMP=0,OV=AUTO,EXTRA=1", &t));

  return true;
}

static bool format_netpie_shadow_json_matches_schema(void)
{
  BridgeTelemetry t;
  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=LIGHT_ON,LDR=345,DARK=1,IR=1,HOLD=12,LAMP=1,OV=AUTO", &t));

  char json[160];
  CHECK(Bridge_FormatShadowJson(&t, json, sizeof(json)));
  CHECK(strcmp(
            json,
            "{\"data\":{\"state\":\"LIGHT_ON\",\"ldr\":345,\"dark\":1,\"ir\":1,"
            "\"hold\":12,\"lamp\":1,\"ov\":\"AUTO\"}}") == 0);

  char tiny[16];
  CHECK(!Bridge_FormatShadowJson(&t, tiny, sizeof(tiny)));
  CHECK(!Bridge_FormatShadowJson(NULL, json, sizeof(json)));
  CHECK(!Bridge_FormatShadowJson(&t, NULL, sizeof(json)));
  CHECK(!Bridge_FormatShadowJson(&t, json, 0U));

  return true;
}

static bool map_override_payload_to_stm32_command(void)
{
  const char *cmd = NULL;

  CHECK(Bridge_MapOverridePayloadToCmd("AUTO", &cmd));
  CHECK(strcmp(cmd, "CMD,OV,AUTO") == 0);

  CHECK(Bridge_MapOverridePayloadToCmd("ON", &cmd));
  CHECK(strcmp(cmd, "CMD,OV,ON") == 0);

  CHECK(Bridge_MapOverridePayloadToCmd("OFF", &cmd));
  CHECK(strcmp(cmd, "CMD,OV,OFF") == 0);

  CHECK(Bridge_MapOverridePayloadToCmd("  on \r\n", &cmd));
  CHECK(strcmp(cmd, "CMD,OV,ON") == 0);

  CHECK(Bridge_MapOverridePayloadToCmd("CMD,OV,AUTO", &cmd));
  CHECK(strcmp(cmd, "CMD,OV,AUTO") == 0);

  CHECK(Bridge_MapOverridePayloadToCmd("CMD,OV,ON", &cmd));
  CHECK(strcmp(cmd, "CMD,OV,ON") == 0);

  CHECK(Bridge_MapOverridePayloadToCmd("CMD,OV,OFF", &cmd));
  CHECK(strcmp(cmd, "CMD,OV,OFF") == 0);

  CHECK(!Bridge_MapOverridePayloadToCmd("", &cmd));
  CHECK(!Bridge_MapOverridePayloadToCmd("   \r\n", &cmd));
  CHECK(!Bridge_MapOverridePayloadToCmd("TOGGLE", &cmd));
  CHECK(!Bridge_MapOverridePayloadToCmd("ON1", &cmd));
  CHECK(!Bridge_MapOverridePayloadToCmd(NULL, &cmd));
  CHECK(!Bridge_MapOverridePayloadToCmd("ON", NULL));

  return true;
}

static bool disconnect_failsafe_triggers_cmd_ov_auto_once_per_drop(void)
{
  BridgeLinkState link;
  bool send_auto = false;

  /* On ESP32 startup/reset while offline, send CMD,OV,AUTO once to clear any
   * prior Remote Override on STM32 before periodic CMD,PING heartbeats start. */
  Bridge_InitLinkState(&link);
  Bridge_EvaluateFailSafe(&link, false, &send_auto);
  CHECK(send_auto);
  CHECK(!link.was_cloud_connected);

  /* Subsequent polls before cloud connection do not spam AUTO. */
  Bridge_EvaluateFailSafe(&link, false, &send_auto);
  CHECK(!send_auto);

  /* Connect to Wi-Fi + NETPIE. */
  Bridge_EvaluateFailSafe(&link, true, &send_auto);
  CHECK(!send_auto);
  CHECK(link.was_cloud_connected);

  /* Drop triggers CMD,OV,AUTO exactly once. */
  Bridge_EvaluateFailSafe(&link, false, &send_auto);
  CHECK(send_auto);
  CHECK(!link.was_cloud_connected);

  /* Subsequent polls while still disconnected do not re-trigger. */
  Bridge_EvaluateFailSafe(&link, false, &send_auto);
  CHECK(!send_auto);

  /* Reconnect and drop again -> triggers once more. */
  Bridge_EvaluateFailSafe(&link, true, &send_auto);
  CHECK(!send_auto);
  Bridge_EvaluateFailSafe(&link, false, &send_auto);
  CHECK(send_auto);

  return true;
}

static bool ping_and_telemetry_publish_cadence_and_wraparound(void)
{
  CHECK(!Bridge_IsElapsed(1999U, 0U, BRIDGE_PING_INTERVAL_MS));
  CHECK(Bridge_IsElapsed(2000U, 0U, BRIDGE_PING_INTERVAL_MS));
  CHECK(Bridge_IsElapsed(499U, UINT32_MAX - 1500U, BRIDGE_PING_INTERVAL_MS));
  CHECK(!Bridge_IsElapsed(498U, UINT32_MAX - 1500U, BRIDGE_PING_INTERVAL_MS));

  BridgeTelemetry a;
  BridgeTelemetry b;
  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=350,DARK=1,IR=0,HOLD=0,LAMP=0,OV=AUTO", &a));
  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=IDLE,LDR=355,DARK=1,IR=0,HOLD=0,LAMP=0,OV=AUTO", &b));

  BridgePublishState pub = {0};

  /* First telemetry sample publishes immediately. */
  CHECK(Bridge_ShouldPublishTelemetry(&pub, &a, 0U, BRIDGE_PUBLISH_INTERVAL_MS));
  Bridge_MarkTelemetryPublished(&pub, &a, 0U);

  /* LDR-only change within 1000 ms is throttled. */
  CHECK(!Bridge_ShouldPublishTelemetry(&pub, &b, 500U,
                                       BRIDGE_PUBLISH_INTERVAL_MS));
  /* After 1000 ms, periodic publish triggers (including wraparound). */
  CHECK(Bridge_ShouldPublishTelemetry(&pub, &b, 1000U,
                                      BRIDGE_PUBLISH_INTERVAL_MS));
  pub.last_publish_ms = UINT32_MAX - 500U;
  CHECK(Bridge_ShouldPublishTelemetry(&pub, &b, 499U,
                                      BRIDGE_PUBLISH_INTERVAL_MS));

  /* State/lamp/override/dark/ir transitions publish immediately even < 1000 ms. */
  pub.last_publish_ms = 0U;
  CHECK(Bridge_ParseStatLine(
      "STAT,STATE=LIGHT_ON,LDR=355,DARK=1,IR=1,HOLD=15,LAMP=1,OV=AUTO", &b));
  CHECK(Bridge_ShouldPublishTelemetry(&pub, &b, 50U, BRIDGE_PUBLISH_INTERVAL_MS));

  return true;
}

int main(void)
{
  if (!parse_valid_stat_lines_for_all_states_and_overrides())
  {
    return 1;
  }
  if (!reject_malformed_or_out_of_range_stat_lines())
  {
    return 1;
  }
  if (!format_netpie_shadow_json_matches_schema())
  {
    return 1;
  }
  if (!map_override_payload_to_stm32_command())
  {
    return 1;
  }
  if (!disconnect_failsafe_triggers_cmd_ov_auto_once_per_drop())
  {
    return 1;
  }
  if (!ping_and_telemetry_publish_cadence_and_wraparound())
  {
    return 1;
  }

  puts("PASS: esp32 bridge protocol");
  return 0;
}
