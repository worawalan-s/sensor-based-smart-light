#ifndef SMART_LIGHT_CONTROLLER_H
#define SMART_LIGHT_CONTROLLER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
  uint32_t hold_duration_ms;
  uint32_t last_presence_tick_ms;
  uint8_t trigger_on_debounce_count;
  uint8_t trigger_on_debounce_progress;
  bool load_energized;
} SmartLightController;

void SmartLightController_Init(SmartLightController *controller,
                               uint32_t hold_duration_ms,
                               uint8_t trigger_on_debounce_count);

bool SmartLightController_Step(SmartLightController *controller,
                               uint32_t now_ms,
                               bool ambient_darkness,
                               bool obstacle_presence);

#endif
