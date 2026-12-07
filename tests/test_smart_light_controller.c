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

static const SmartLightConfig k_default_config = {
    .hold_duration_ms = 15000U,
    .optical_settle_duration_ms = 1000U,
    .qualified_trigger_event_debounce_count = 2U,
    .obstacle_presence_assert_debounce_count = 4U};

static bool start_hold_duration_with_qualified_trigger_event(
    SmartLightController *controller)
{
  SmartLightController_Init(controller, &k_default_config);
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

static bool light_lockout_suspends_ambient_darkness_evaluation_while_energized(void)
{
  SmartLightController controller;
  SmartLightController_Init(&controller, &k_default_config);
  CHECK(SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 0U));
  CHECK(!SmartLightController_Step(&controller, 0U, true, true));
  CHECK(SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 50U));
  CHECK(SmartLightController_Step(&controller, 50U, true, true));
  CHECK(controller.state == SMART_LIGHT_STATE_LIGHT_ON);
  CHECK(!SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 50U));
  CHECK(!SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 100U));
  CHECK(SmartLightController_Step(&controller, 100U, false, false));
  CHECK(SmartLightController_Step(&controller, 15049U, false, false));
  return true;
}

static bool obstacle_presence_refreshes_hold_duration_during_light_lockout(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(!SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 5000U));
  CHECK(SmartLightController_Step(&controller, 5000U, false, true));
  CHECK(SmartLightController_Step(&controller, 5050U, false, true));
  CHECK(SmartLightController_Step(&controller, 5100U, false, true));
  CHECK(SmartLightController_Step(&controller, 5150U, false, true));
  CHECK(controller.last_obstacle_presence_tick_ms == 5150U);
  CHECK(SmartLightController_Step(&controller, 20149U, false, false));
  CHECK(!SmartLightController_Step(&controller, 20150U, false, false));
  return true;
}

static bool hold_expiry_deenergizes_load_and_enters_optical_settle(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(!SmartLightController_Step(&controller, 15050U, true, false));
  CHECK(!controller.load_energized);
  CHECK(controller.state == SMART_LIGHT_STATE_OPTICAL_SETTLE);
  CHECK(controller.optical_settle_start_tick_ms == 15050U);
  return true;
}

static bool ambient_darkness_is_not_evaluated_during_optical_settle(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(!SmartLightController_Step(&controller, 15050U, false, false));
  CHECK(!SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 15050U));
  CHECK(!SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 16049U));
  CHECK(!SmartLightController_Step(&controller, 15500U, true, true));
  CHECK(!SmartLightController_Step(&controller, 16000U, true, true));
  CHECK(!SmartLightController_Step(&controller, 16049U, true, true));
  CHECK(!controller.load_energized);
  CHECK(controller.state == SMART_LIGHT_STATE_OPTICAL_SETTLE);
  CHECK(controller.qualified_trigger_event_debounce_progress == 0U);
  return true;
}

static bool still_dark_still_present_obstacle_reactivates_after_optical_settle(void)
{
  SmartLightController controller;
  CHECK(start_hold_duration_with_qualified_trigger_event(&controller));
  CHECK(!SmartLightController_Step(&controller, 15050U, false, false));
  CHECK(SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 16050U));
  CHECK(!SmartLightController_Step(&controller, 16050U, true, true));
  CHECK(controller.state == SMART_LIGHT_STATE_IDLE);
  CHECK(controller.qualified_trigger_event_debounce_progress == 1U);
  CHECK(SmartLightController_Step(&controller, 16100U, true, true));
  CHECK(controller.load_energized);
  CHECK(controller.state == SMART_LIGHT_STATE_LIGHT_ON);
  return true;
}

static bool optical_settle_handles_uint32_tick_wraparound(void)
{
  SmartLightController controller;
  SmartLightController_Init(&controller, &k_default_config);
  CHECK(!SmartLightController_Step(&controller, UINT32_MAX - 16000U, true, true));
  CHECK(SmartLightController_Step(&controller, UINT32_MAX - 15950U, true, true));
  /* Trigger tick = UINT32_MAX - 15950; expiry after +15000 = UINT32_MAX - 950 */
  uint32_t expiry_tick = UINT32_MAX - 950U;
  CHECK(!SmartLightController_Step(&controller, expiry_tick, false, false));
  CHECK(controller.state == SMART_LIGHT_STATE_OPTICAL_SETTLE);
  /* Settle period = 1000 ms across UINT32_MAX wraparound -> completes at tick 49 */
  CHECK(!SmartLightController_ShouldEvaluateAmbientDarkness(&controller, UINT32_MAX));
  CHECK(!SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 48U));
  CHECK(!SmartLightController_Step(&controller, 48U, true, true));
  CHECK(SmartLightController_ShouldEvaluateAmbientDarkness(&controller, 49U));
  CHECK(!SmartLightController_Step(&controller, 49U, true, true));
  CHECK(controller.state == SMART_LIGHT_STATE_IDLE);
  CHECK(SmartLightController_Step(&controller, 99U, true, true));
  CHECK(controller.state == SMART_LIGHT_STATE_LIGHT_ON);
  return true;
}

static bool remote_override_returns_through_existing_optical_settle(void)
{
  SmartLightController override_controller;
  SmartLightController_Init(&override_controller, &k_default_config);
  SmartLightController_SetOverride(&override_controller, SMART_LIGHT_OVERRIDE_AUTO, 50U);
  CHECK(override_controller.state == SMART_LIGHT_STATE_IDLE);
  SmartLightController_SetOverride(&override_controller, SMART_LIGHT_OVERRIDE_ON, 100U);
  CHECK(override_controller.state == SMART_LIGHT_STATE_REMOTE_OVERRIDE);
  CHECK(SmartLightController_Step(&override_controller, 150U, false, false));
  SmartLightController_SetOverride(&override_controller, SMART_LIGHT_OVERRIDE_AUTO, 200U);
  CHECK(override_controller.state == SMART_LIGHT_STATE_OPTICAL_SETTLE);
  CHECK(!SmartLightController_ShouldEvaluateAmbientDarkness(&override_controller, 1199U));
  CHECK(SmartLightController_ShouldEvaluateAmbientDarkness(&override_controller, 1200U));
  SmartLightController_SetOverride(&override_controller, SMART_LIGHT_OVERRIDE_OFF, 1300U);
  SmartLightController_SetOverride(&override_controller, SMART_LIGHT_OVERRIDE_AUTO, 1400U);
  CHECK(override_controller.state == SMART_LIGHT_STATE_IDLE);
  return true;
}

int main(void)
{
  if (!remote_override_returns_through_existing_optical_settle())
  {
    return 1;
  }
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
  if (!light_lockout_suspends_ambient_darkness_evaluation_while_energized())
  {
    return 1;
  }
  if (!obstacle_presence_refreshes_hold_duration_during_light_lockout())
  {
    return 1;
  }
  if (!hold_expiry_deenergizes_load_and_enters_optical_settle())
  {
    return 1;
  }
  if (!ambient_darkness_is_not_evaluated_during_optical_settle())
  {
    return 1;
  }
  if (!still_dark_still_present_obstacle_reactivates_after_optical_settle())
  {
    return 1;
  }
  if (!optical_settle_handles_uint32_tick_wraparound())
  {
    return 1;
  }

  puts("PASS: smart light controller");
  return 0;
}
