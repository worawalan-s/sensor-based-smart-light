#ifndef ESP32_NETPIE_BRIDGE_PROTOCOL_H
#define ESP32_NETPIE_BRIDGE_PROTOCOL_H

#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BRIDGE_UART_BAUD 115200U
#define BRIDGE_PING_INTERVAL_MS 2000U
#define BRIDGE_PUBLISH_INTERVAL_MS 1000U

#ifdef __cplusplus
#define BRIDGE_INLINE inline
#else
#define BRIDGE_INLINE static inline
#endif

typedef struct
{
  char state[20];
  uint16_t ldr;
  uint8_t dark;
  uint8_t ir;
  uint32_t hold;
  uint8_t lamp;
  char ov[8];
} BridgeTelemetry;

typedef struct
{
  bool was_cloud_connected;
} BridgeLinkState;

BRIDGE_INLINE bool Bridge_StringEqualsAny(const char *value,
                                          const char *const *allowed,
                                          size_t count)
{
  for (size_t i = 0U; i < count; i++)
  {
    if (strcmp(value, allowed[i]) == 0)
    {
      return true;
    }
  }
  return false;
}

BRIDGE_INLINE bool Bridge_ParseTokenValue(const char **cursor,
                                          const char *prefix,
                                          char *out_buf,
                                          size_t out_cap,
                                          bool expect_trailing_comma)
{
  size_t prefix_len = strlen(prefix);
  if (strncmp(*cursor, prefix, prefix_len) != 0)
  {
    return false;
  }

  const char *start = *cursor + prefix_len;
  const char *end = start;
  while ((*end != '\0') && (*end != ',') && (*end != '\r') && (*end != '\n'))
  {
    end++;
  }

  size_t len = (size_t)(end - start);
  if ((len == 0U) || (len >= out_cap))
  {
    return false;
  }

  memcpy(out_buf, start, len);
  out_buf[len] = '\0';

  if (expect_trailing_comma)
  {
    if (*end != ',')
    {
      return false;
    }
    *cursor = end + 1;
  }
  else
  {
    while ((*end == '\r') || (*end == '\n'))
    {
      end++;
    }
    if (*end != '\0')
    {
      return false;
    }
    *cursor = end;
  }

  return true;
}

BRIDGE_INLINE bool Bridge_ParseUnsignedRange(const char *str,
                                             uint32_t max_val,
                                             uint32_t *out_val)
{
  if ((str == NULL) || (*str == '\0'))
  {
    return false;
  }

  for (const char *p = str; *p != '\0'; p++)
  {
    if (!isdigit((unsigned char)*p))
    {
      return false;
    }
  }

  char *end = NULL;
  unsigned long parsed = strtoul(str, &end, 10);
  if ((end == str) || (*end != '\0') || (parsed > (unsigned long)max_val))
  {
    return false;
  }

  *out_val = (uint32_t)parsed;
  return true;
}

BRIDGE_INLINE bool Bridge_ParseStatLine(const char *line, BridgeTelemetry *out)
{
  static const char *const k_valid_states[] = {
      "IDLE", "LIGHT_ON", "OPTICAL_SETTLE", "REMOTE_OVERRIDE"};
  static const char *const k_valid_overrides[] = {"AUTO", "ON", "OFF"};

  if ((line == NULL) || (out == NULL))
  {
    return false;
  }

  const char *cursor = line;
  if (strncmp(cursor, "STAT,", 5U) != 0)
  {
    return false;
  }
  cursor += 5U;

  BridgeTelemetry parsed;
  memset(&parsed, 0, sizeof(parsed));

  char num_buf[16];
  uint32_t num_val = 0U;

  if (!Bridge_ParseTokenValue(&cursor, "STATE=", parsed.state,
                              sizeof(parsed.state), true) ||
      !Bridge_StringEqualsAny(parsed.state, k_valid_states, 4U))
  {
    return false;
  }

  if (!Bridge_ParseTokenValue(&cursor, "LDR=", num_buf, sizeof(num_buf), true) ||
      !Bridge_ParseUnsignedRange(num_buf, 4095U, &num_val))
  {
    return false;
  }
  parsed.ldr = (uint16_t)num_val;

  if (!Bridge_ParseTokenValue(&cursor, "DARK=", num_buf, sizeof(num_buf), true) ||
      !Bridge_ParseUnsignedRange(num_buf, 1U, &num_val))
  {
    return false;
  }
  parsed.dark = (uint8_t)num_val;

  if (!Bridge_ParseTokenValue(&cursor, "IR=", num_buf, sizeof(num_buf), true) ||
      !Bridge_ParseUnsignedRange(num_buf, 1U, &num_val))
  {
    return false;
  }
  parsed.ir = (uint8_t)num_val;

  if (!Bridge_ParseTokenValue(&cursor, "HOLD=", num_buf, sizeof(num_buf), true) ||
      !Bridge_ParseUnsignedRange(num_buf, 86400U, &num_val))
  {
    return false;
  }
  parsed.hold = num_val;

  if (!Bridge_ParseTokenValue(&cursor, "LAMP=", num_buf, sizeof(num_buf), true) ||
      !Bridge_ParseUnsignedRange(num_buf, 1U, &num_val))
  {
    return false;
  }
  parsed.lamp = (uint8_t)num_val;

  if (!Bridge_ParseTokenValue(&cursor, "OV=", parsed.ov, sizeof(parsed.ov),
                              false) ||
      !Bridge_StringEqualsAny(parsed.ov, k_valid_overrides, 3U))
  {
    return false;
  }

  *out = parsed;
  return true;
}

BRIDGE_INLINE bool Bridge_FormatShadowJson(const BridgeTelemetry *t,
                                           char *buf,
                                           size_t cap)
{
  if ((t == NULL) || (buf == NULL) || (cap == 0U))
  {
    return false;
  }

  int written = snprintf(
      buf, cap,
      "{\"data\":{\"state\":\"%s\",\"ldr\":%u,\"dark\":%u,\"ir\":%u,"
      "\"hold\":%lu,\"lamp\":%u,\"ov\":\"%s\"}}",
      t->state, (unsigned int)t->ldr, (unsigned int)t->dark,
      (unsigned int)t->ir, (unsigned long)t->hold, (unsigned int)t->lamp,
      t->ov);

  return (written > 0) && ((size_t)written < cap);
}

BRIDGE_INLINE bool Bridge_MapOverridePayloadToCmd(const char *payload,
                                                const char **out_cmd)
{
  static const struct
  {
    const char *input;
    const char *cmd;
  } k_mappings[] = {
      {"AUTO", "CMD,OV,AUTO"},
      {"CMD,OV,AUTO", "CMD,OV,AUTO"},
      {"ON", "CMD,OV,ON"},
      {"CMD,OV,ON", "CMD,OV,ON"},
      {"OFF", "CMD,OV,OFF"},
      {"CMD,OV,OFF", "CMD,OV,OFF"},
  };

  if ((payload == NULL) || (out_cmd == NULL))
  {
    return false;
  }

  const char *start = payload;
  while ((*start != '\0') && isspace((unsigned char)*start))
  {
    start++;
  }

  size_t len = strlen(start);
  while ((len > 0U) && isspace((unsigned char)start[len - 1U]))
  {
    len--;
  }

  if ((len == 0U) || (len >= 24U))
  {
    return false;
  }

  char normalized[24];
  for (size_t i = 0U; i < len; i++)
  {
    normalized[i] = (char)toupper((unsigned char)start[i]);
  }
  normalized[len] = '\0';

  for (size_t i = 0U; i < sizeof(k_mappings) / sizeof(k_mappings[0]); i++)
  {
    if (strcmp(normalized, k_mappings[i].input) == 0)
    {
      *out_cmd = k_mappings[i].cmd;
      return true;
    }
  }

  return false;
}

BRIDGE_INLINE void Bridge_EvaluateFailSafe(BridgeLinkState *link,
                                           bool cloud_connected,
                                           bool *out_send_auto)
{
  if ((link == NULL) || (out_send_auto == NULL))
  {
    return;
  }

  *out_send_auto = link->was_cloud_connected && !cloud_connected;
  link->was_cloud_connected = cloud_connected;
}

BRIDGE_INLINE bool Bridge_ShouldSendPing(uint32_t now_ms,
                                         uint32_t last_ping_ms,
                                         uint32_t interval_ms)
{
  return (now_ms - last_ping_ms) >= interval_ms;
}

BRIDGE_INLINE bool Bridge_ShouldPublishTelemetry(
    bool has_published,
    const BridgeTelemetry *last_published,
    const BridgeTelemetry *current,
    uint32_t now_ms,
    uint32_t last_publish_ms,
    uint32_t interval_ms)
{
  if (current == NULL)
  {
    return false;
  }

  if (!has_published || (last_published == NULL))
  {
    return true;
  }

  if ((strcmp(last_published->state, current->state) != 0) ||
      (strcmp(last_published->ov, current->ov) != 0) ||
      (last_published->lamp != current->lamp) ||
      (last_published->dark != current->dark) ||
      (last_published->ir != current->ir))
  {
    return true;
  }

  return (now_ms - last_publish_ms) >= interval_ms;
}

#endif /* ESP32_NETPIE_BRIDGE_PROTOCOL_H */
