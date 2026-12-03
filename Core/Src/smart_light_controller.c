#include "smart_light_controller.h"

void SmartLightController_Init(SmartLightController *controller,
                               uint32_t hold_duration_ms,
                               uint8_t trigger_on_debounce_count)
{
  controller->hold_duration_ms = hold_duration_ms;
  controller->last_presence_tick_ms = 0U;
  controller->trigger_on_debounce_count = trigger_on_debounce_count;
  controller->trigger_on_debounce_progress = 0U;
  controller->load_energized = false;
}

bool SmartLightController_Step(SmartLightController *controller,
                               uint32_t now_ms,
                               bool ambient_darkness,
                               bool obstacle_presence)
{
  if (controller->load_energized)
  {
    if (obstacle_presence)
    {
      controller->last_presence_tick_ms = now_ms;
    }
    else if ((now_ms - controller->last_presence_tick_ms) >= controller->hold_duration_ms)
    {
      controller->load_energized = false;
    }
    return controller->load_energized;
  }

  bool qualified_trigger_event = ambient_darkness && obstacle_presence;

  if (!qualified_trigger_event)
  {
    controller->trigger_on_debounce_progress = 0U;
    return controller->load_energized;
  }

  controller->trigger_on_debounce_progress++;
  if (controller->trigger_on_debounce_progress >= controller->trigger_on_debounce_count)
  {
    controller->load_energized = true;
    controller->last_presence_tick_ms = now_ms;
    controller->trigger_on_debounce_progress = 0U;
  }

  return controller->load_energized;
}
