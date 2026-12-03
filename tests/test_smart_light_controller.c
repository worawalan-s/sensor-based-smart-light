#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "smart_light_controller_under_test.inc"

#define CHECK(condition)                                                        \
  do                                                                            \
  {                                                                             \
    if (!(condition))                                                           \
    {                                                                           \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);     \
      return false;                                                             \
    }                                                                           \
  } while (0)

static bool qualified_trigger_event_energizes_after_debounce(void)
{
  SmartLightController controller;
  SmartLightController_Init(&controller, 15000U, 2U);

  CHECK(!SmartLightController_Step(&controller, 0U, true, true));
  CHECK(SmartLightController_Step(&controller, 50U, true, true));
  return true;
}

static bool load_deenergizes_only_after_full_hold_duration(void)
{
  SmartLightController controller;
  SmartLightController_Init(&controller, 15000U, 2U);

  CHECK(!SmartLightController_Step(&controller, 0U, true, true));
  CHECK(SmartLightController_Step(&controller, 50U, true, true));
  CHECK(SmartLightController_Step(&controller, 15049U, false, false));
  CHECK(!SmartLightController_Step(&controller, 15050U, false, false));
  return true;
}

static bool obstacle_presence_refreshes_hold_duration_while_load_is_energized(void)
{
  SmartLightController controller;
  SmartLightController_Init(&controller, 15000U, 2U);

  CHECK(!SmartLightController_Step(&controller, 0U, true, true));
  CHECK(SmartLightController_Step(&controller, 50U, true, true));
  CHECK(SmartLightController_Step(&controller, 10000U, false, true));
  CHECK(SmartLightController_Step(&controller, 24999U, false, false));
  CHECK(!SmartLightController_Step(&controller, 25000U, false, false));
  return true;
}

int main(void)
{
  if (!qualified_trigger_event_energizes_after_debounce())
  {
    return 1;
  }
  if (!load_deenergizes_only_after_full_hold_duration())
  {
    return 1;
  }
  if (!obstacle_presence_refreshes_hold_duration_while_load_is_energized())
  {
    return 1;
  }

  puts("PASS: smart light controller");
  return 0;
}
