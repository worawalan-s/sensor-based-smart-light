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

static bool start_hold_duration_with_qualified_trigger_event(
    SmartLightController *controller)
{
  SmartLightController_Init(controller, 15000U, 2U, 4U);
  if (SmartLightController_Step(controller, 0U, true, true))
  {
    return false;
  }
  return SmartLightController_Step(controller, 50U, true, true);
}

static bool qualified_trigger_event_energizes_after_debounce(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  return true;
}

static bool load_deenergizes_only_after_full_hold_duration(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(SmartLightController_Step(&controller, 15049U, false, false));
  CHECK(!SmartLightController_Step(&controller, 15050U, false, false));
  return true;
}

static bool obstacle_presence_refreshes_hold_duration_while_load_is_energized(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(SmartLightController_Step(&controller, 10000U, false, true));
  CHECK(SmartLightController_Step(&controller, 10050U, false, true));
  CHECK(SmartLightController_Step(&controller, 10100U, false, true));
  CHECK(SmartLightController_Step(&controller, 10150U, false, true));
  CHECK(SmartLightController_Step(&controller, 25149U, false, false));
  CHECK(!SmartLightController_Step(&controller, 25150U, false, false));
  return true;
}

static bool short_obstacle_presence_flicker_does_not_refresh_hold_duration(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(SmartLightController_Step(&controller, 14900U, false, true));
  CHECK(SmartLightController_Step(&controller, 15049U, false, false));
  CHECK(!SmartLightController_Step(&controller, 15050U, false, false));
  return true;
}

static bool unconfirmed_obstacle_presence_at_hold_expiry_does_not_delay_shutdown(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(SmartLightController_Step(&controller, 14850U, false, true));
  CHECK(SmartLightController_Step(&controller, 14900U, false, true));
  CHECK(SmartLightController_Step(&controller, 14950U, false, true));
  CHECK(!SmartLightController_Step(&controller, 15050U, false, true));
  CHECK(controller.obstacle_presence_assert_debounce_progress == 0U);
  return true;
}

static bool confirmed_obstacle_presence_before_hold_expiry_refreshes_timer(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(SmartLightController_Step(&controller, 14850U, false, true));
  CHECK(SmartLightController_Step(&controller, 14900U, false, true));
  CHECK(SmartLightController_Step(&controller, 14950U, false, true));
  CHECK(SmartLightController_Step(&controller, 15000U, false, true));
  CHECK(SmartLightController_Step(&controller, 29999U, false, false));
  CHECK(!SmartLightController_Step(&controller, 30000U, false, false));
  return true;
}

static bool obstacle_presence_assert_debounce_resets_after_clear_sample(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(SmartLightController_Step(&controller, 5000U, false, true));
  CHECK(SmartLightController_Step(&controller, 5050U, false, true));
  CHECK(SmartLightController_Step(&controller, 5100U, false, true));
  CHECK(SmartLightController_Step(&controller, 5150U, false, false));
  CHECK(controller.obstacle_presence_assert_debounce_progress == 0U);
  CHECK(SmartLightController_Step(&controller, 5200U, false, true));
  CHECK(controller.obstacle_presence_assert_debounce_progress == 1U);
  CHECK(controller.last_obstacle_presence_tick_ms == 50U);
  return true;
}

static bool single_flickers_do_not_accumulate_into_hold_refresh(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(SmartLightController_Step(&controller, 5000U, false, true));
  CHECK(SmartLightController_Step(&controller, 5050U, false, false));
  CHECK(SmartLightController_Step(&controller, 5100U, false, true));
  CHECK(SmartLightController_Step(&controller, 5150U, false, false));
  CHECK(SmartLightController_Step(&controller, 5200U, false, true));
  CHECK(SmartLightController_Step(&controller, 15049U, false, false));
  CHECK(!SmartLightController_Step(&controller, 15050U, false, false));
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
  if (!short_obstacle_presence_flicker_does_not_refresh_hold_duration())
  {
    return 1;
  }
  if (!unconfirmed_obstacle_presence_at_hold_expiry_does_not_delay_shutdown())
  {
    return 1;
  }
  if (!confirmed_obstacle_presence_before_hold_expiry_refreshes_timer())
  {
    return 1;
  }
  if (!obstacle_presence_assert_debounce_resets_after_clear_sample())
  {
    return 1;
  }
  if (!single_flickers_do_not_accumulate_into_hold_refresh())
  {
    return 1;
  }

  puts("PASS: smart light controller");
  return 0;
}
