/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* SMART_LIGHT_CONTROLLER_TYPES_BEGIN */
typedef enum
{
  SMART_LIGHT_STATE_IDLE = 0U,
  SMART_LIGHT_STATE_LIGHT_ON = 1U,
  SMART_LIGHT_STATE_OPTICAL_SETTLE = 2U,
  SMART_LIGHT_STATE_REMOTE_OVERRIDE = 3U
} SmartLightState;

typedef enum { SMART_LIGHT_OVERRIDE_AUTO, SMART_LIGHT_OVERRIDE_ON,
               SMART_LIGHT_OVERRIDE_OFF } SmartLightOverride;

typedef struct
{
  uint32_t hold_duration_ms;
  uint32_t optical_settle_duration_ms;
  uint8_t qualified_trigger_event_debounce_count;
  uint8_t obstacle_presence_assert_debounce_count;
} SmartLightConfig;

typedef struct
{
  SmartLightState state;
  SmartLightOverride override;
  uint32_t hold_duration_ms;
  uint32_t optical_settle_duration_ms;
  uint32_t last_obstacle_presence_tick_ms;
  uint32_t optical_settle_start_tick_ms;
  uint8_t qualified_trigger_event_debounce_count;
  uint8_t qualified_trigger_event_debounce_progress;
  uint8_t obstacle_presence_assert_debounce_count;
  uint8_t obstacle_presence_assert_debounce_progress;
  bool load_energized;
} SmartLightController;
/* SMART_LIGHT_CONTROLLER_TYPES_END */
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* Calibrated operating values from Issue #6 real-module measurements.
 * Physical KY-018 divider on this hardware produces lower ADC counts under
 * Ambient Darkness (~330-364 dark vs ~3116-3494 bright), so
 * LDR_DARK_WHEN_ADC_ABOVE is 0U. */
#define LDR_DARK_WHEN_ADC_ABOVE          0U
#define LDR_DARK_THRESHOLD               1800U
#define LDR_HYSTERESIS                   250U
#define LDR_SAMPLE_COUNT                 4U
#define LDR_ADC_TIMEOUT_MS               10U
#define SENSOR_POLL_INTERVAL_MS          50U
#define IR_POLL_INTERVAL_MS              10U
#define IR_CONFIDENCE_MAX                20U
#define IR_CONFIDENCE_ON_THRESHOLD       6U
#define TRIGGER_ON_DEBOUNCE_COUNT        2U
#define OBSTACLE_PRESENCE_ASSERT_DEBOUNCE_COUNT 4U
#define HOLD_DURATION_MS                 15000U
#define OPTICAL_SETTLE_DURATION_MS       1000U
#define BRIDGE_HEARTBEAT_TIMEOUT_MS      10000U
#define BRIDGE_TELEMETRY_INTERVAL_MS       500U
#define BRIDGE_LINE_CAPACITY                32U
#define BRIDGE_TX_CAPACITY                 128U
#define RELAY_SWITCH_BLANKING_MS         200U

/* Issue #6 calibration telemetry over USART2 (ST-LINK VCP, 115200 8N1).
 * Set to 1U only during bench calibration (adds extra ADC reads and
 * blocking UART TX up to CALIBRATION_UART_TIMEOUT_MS per log line). */
#define CALIBRATION_TELEMETRY_ENABLED    0U
#define CALIBRATION_LOG_INTERVAL_MS          250U
#define CALIBRATION_SETTLE_LOG_MS            100U
#define CALIBRATION_UART_TIMEOUT_MS          20U
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
static uint32_t g_last_sensor_poll_tick = 0U;
static uint32_t g_last_ir_poll_tick = 0U;
static uint32_t g_last_relay_switch_tick = 0U;
static bool g_ambient_darkness_active = false;
static bool g_obstacle_presence_active = false;
static uint8_t g_ir_confidence = 0U;
static bool g_ldr_filter_initialized = false;
static uint16_t g_ldr_filtered_adc = 0U;
static bool g_load_energized = false;
static SmartLightController g_smart_light_controller;
static uint8_t g_bridge_rx_byte;
static volatile uint8_t g_bridge_rx_head;
static volatile uint8_t g_bridge_rx_tail;
static uint8_t g_bridge_rx_ring[64];
static char g_bridge_line[BRIDGE_LINE_CAPACITY];
static uint8_t g_bridge_line_length;
static bool g_bridge_discard_line;
static uint32_t g_bridge_last_valid_tick;
static bool g_bridge_seen_traffic;
static uint32_t g_bridge_last_telemetry_tick;
static char g_bridge_tx[BRIDGE_TX_CAPACITY];
static char g_bridge_pending_tx[BRIDGE_TX_CAPACITY];
static volatile bool g_bridge_tx_busy;
static bool g_bridge_pending;
static bool g_bridge_status_due;
static volatile bool g_bridge_rx_overflow;
#if CALIBRATION_TELEMETRY_ENABLED
static uint32_t g_last_calibration_log_tick = 0U;
static SmartLightState g_last_logged_state = SMART_LIGHT_STATE_IDLE;
#endif
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_ADC1_Init(void);
/* USER CODE BEGIN PFP */
static void AmbientDarkness_ResetFilter(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* SMART_LIGHT_CONTROLLER_FUNCTIONS_BEGIN */
static void SmartLightController_Init(SmartLightController *controller,
                                      const SmartLightConfig *config)
{
  controller->state = SMART_LIGHT_STATE_IDLE;
  controller->override = SMART_LIGHT_OVERRIDE_AUTO;
  controller->hold_duration_ms = config->hold_duration_ms;
  controller->optical_settle_duration_ms = config->optical_settle_duration_ms;
  controller->last_obstacle_presence_tick_ms = 0U;
  controller->optical_settle_start_tick_ms = 0U;
  controller->qualified_trigger_event_debounce_count =
      config->qualified_trigger_event_debounce_count;
  controller->qualified_trigger_event_debounce_progress = 0U;
  controller->obstacle_presence_assert_debounce_count =
      config->obstacle_presence_assert_debounce_count;
  controller->obstacle_presence_assert_debounce_progress = 0U;
  controller->load_energized = false;
}

static bool SmartLightController_IsOpticalSettleElapsed(
    const SmartLightController *controller,
    uint32_t now_ms)
{
  return (now_ms - controller->optical_settle_start_tick_ms) >=
         controller->optical_settle_duration_ms;
}

static bool SmartLightController_ShouldEvaluateAmbientDarkness(
    const SmartLightController *controller,
    uint32_t now_ms)
{
  if (controller->state == SMART_LIGHT_STATE_IDLE)
  {
    return true;
  }

  if (controller->state == SMART_LIGHT_STATE_OPTICAL_SETTLE)
  {
    return SmartLightController_IsOpticalSettleElapsed(controller, now_ms);
  }

  return false;
}

static bool SmartLightController_Step(SmartLightController *controller,
                                      uint32_t now_ms,
                                      bool ambient_darkness,
                                      bool obstacle_presence)
{
  if (controller->state == SMART_LIGHT_STATE_REMOTE_OVERRIDE)
  {
    return controller->load_energized;
  }
  if (controller->state == SMART_LIGHT_STATE_LIGHT_ON)
  {
    /* Light Lockout: ignore ambient_darkness while the load is energized.
     * Confirm raw KY-032 assertions before treating them as Obstacle Presence;
     * once confirmed, every sensor poll refreshes the Hold Duration. */
    if ((now_ms - controller->last_obstacle_presence_tick_ms) >=
        controller->hold_duration_ms)
    {
      if ((controller->obstacle_presence_assert_debounce_progress <
           controller->obstacle_presence_assert_debounce_count) ||
          !obstacle_presence)
      {
        controller->load_energized = false;
        controller->state = SMART_LIGHT_STATE_OPTICAL_SETTLE;
        controller->optical_settle_start_tick_ms = now_ms;
        controller->obstacle_presence_assert_debounce_progress = 0U;
        controller->qualified_trigger_event_debounce_progress = 0U;
        return controller->load_energized;
      }
    }

    if (obstacle_presence)
    {
      if (controller->obstacle_presence_assert_debounce_progress <
          controller->obstacle_presence_assert_debounce_count)
      {
        controller->obstacle_presence_assert_debounce_progress++;
      }

      if (controller->obstacle_presence_assert_debounce_progress >=
          controller->obstacle_presence_assert_debounce_count)
      {
        controller->last_obstacle_presence_tick_ms = now_ms;
      }
    }
    else
    {
      controller->obstacle_presence_assert_debounce_progress = 0U;
    }

    return controller->load_energized;
  }

  if (controller->state == SMART_LIGHT_STATE_OPTICAL_SETTLE)
  {
    if (!SmartLightController_IsOpticalSettleElapsed(controller, now_ms))
    {
      controller->load_energized = false;
      controller->qualified_trigger_event_debounce_progress = 0U;
      return controller->load_energized;
    }

    controller->state = SMART_LIGHT_STATE_IDLE;
  }

  bool qualified_trigger_event = ambient_darkness && obstacle_presence;

  if (!qualified_trigger_event)
  {
    controller->qualified_trigger_event_debounce_progress = 0U;
    return controller->load_energized;
  }

  controller->qualified_trigger_event_debounce_progress++;
  if (controller->qualified_trigger_event_debounce_progress >=
      controller->qualified_trigger_event_debounce_count)
  {
    controller->load_energized = true;
    controller->state = SMART_LIGHT_STATE_LIGHT_ON;
    controller->last_obstacle_presence_tick_ms = now_ms;
    controller->qualified_trigger_event_debounce_progress = 0U;
  }

  return controller->load_energized;
}
static void SmartLightController_SetOverride(SmartLightController *controller,
                                              SmartLightOverride mode,
                                              uint32_t now_ms)
{
  if (mode == SMART_LIGHT_OVERRIDE_AUTO &&
      controller->override == SMART_LIGHT_OVERRIDE_AUTO)
  {
    return;
  }
  bool was_on = controller->load_energized;
  controller->override = mode;
  controller->qualified_trigger_event_debounce_progress = 0U;
  controller->obstacle_presence_assert_debounce_progress = 0U;
  if (mode == SMART_LIGHT_OVERRIDE_AUTO)
  {
    controller->load_energized = false;
    controller->state = was_on ? SMART_LIGHT_STATE_OPTICAL_SETTLE : SMART_LIGHT_STATE_IDLE;
    controller->optical_settle_start_tick_ms = now_ms;
  }
  else
  {
    controller->state = SMART_LIGHT_STATE_REMOTE_OVERRIDE;
    controller->load_energized = (mode == SMART_LIGHT_OVERRIDE_ON);
  }
}
/* SMART_LIGHT_CONTROLLER_FUNCTIONS_END */

static void IlluminationLoad_ForceSafeOff(void)
{
  HAL_GPIO_WritePin(RELAY_CTRL_GPIO_Port, RELAY_CTRL_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
}

/* Drive KY-019 relay control (PA4) and onboard LD2 indicator (PA5): active-HIGH energizes. */
static void IlluminationLoad_SetEnergized(bool energized)
{
  if (energized)
  {
    HAL_GPIO_WritePin(RELAY_CTRL_GPIO_Port, RELAY_CTRL_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);
  }
  else
  {
    IlluminationLoad_ForceSafeOff();
  }
}

static void Bridge_ApplyLoad(uint32_t now)
{
  bool energized = g_smart_light_controller.load_energized;
  if (energized != g_load_energized)
  {
    g_load_energized = energized;
    g_last_relay_switch_tick = now;
    IlluminationLoad_SetEnergized(energized);
    if (!energized)
    {
      AmbientDarkness_ResetFilter();
    }
  }
}

static void Bridge_Queue(const char *line)
{
  /* One pending ACK takes priority over periodic status. */
  if (!g_bridge_pending || strncmp(line, "ACK,", 4U) == 0)
  {
    (void)snprintf(g_bridge_pending_tx, sizeof(g_bridge_pending_tx), "%s", line);
    g_bridge_pending = true;
  }
}

static void Bridge_SendPending(void)
{
  if (!g_bridge_tx_busy && g_bridge_pending)
  {
    (void)snprintf(g_bridge_tx, sizeof(g_bridge_tx), "%s", g_bridge_pending_tx);
    g_bridge_pending = false;
    g_bridge_tx_busy = true;
    if (HAL_UART_Transmit_IT(&huart1, (uint8_t *)g_bridge_tx,
                             (uint16_t)strlen(g_bridge_tx)) != HAL_OK)
    {
      g_bridge_tx_busy = false;
    }
  }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    g_bridge_tx_busy = false;
  }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    uint8_t next = (uint8_t)((g_bridge_rx_head + 1U) % sizeof(g_bridge_rx_ring));
    if (next != g_bridge_rx_tail)
    {
      g_bridge_rx_ring[g_bridge_rx_head] = g_bridge_rx_byte;
      g_bridge_rx_head = next;
    }
    else
    {
      g_bridge_rx_overflow = true;
    }
    (void)HAL_UART_Receive_IT(&huart1, &g_bridge_rx_byte, 1U);
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    (void)HAL_UART_Receive_IT(&huart1, &g_bridge_rx_byte, 1U);
  }
}

static void Bridge_ProcessLine(uint32_t now)
{
  SmartLightOverride mode;
  if (strcmp(g_bridge_line, "CMD,PING") == 0)
  {
    g_bridge_status_due = true;
    Bridge_Queue("ACK,CMD,PING\n");
  }
  else
  {
    if (strcmp(g_bridge_line, "CMD,OV,AUTO") == 0) mode = SMART_LIGHT_OVERRIDE_AUTO;
    else if (strcmp(g_bridge_line, "CMD,OV,ON") == 0) mode = SMART_LIGHT_OVERRIDE_ON;
    else if (strcmp(g_bridge_line, "CMD,OV,OFF") == 0) mode = SMART_LIGHT_OVERRIDE_OFF;
    else return;
    SmartLightController_SetOverride(&g_smart_light_controller, mode, now);
    Bridge_ApplyLoad(now);
    char ack[24];
    (void)snprintf(ack, sizeof(ack), "ACK,%s\n", g_bridge_line);
    Bridge_Queue(ack);
    g_bridge_status_due = true;
  }
  g_bridge_seen_traffic = true;
  g_bridge_last_valid_tick = now;
}

static void Bridge_Step(uint32_t now)
{
  if (g_bridge_rx_overflow)
  {
    g_bridge_rx_tail = g_bridge_rx_head;
    g_bridge_line_length = 0U;
    g_bridge_discard_line = true;
    g_bridge_rx_overflow = false;
  }
  while (g_bridge_rx_tail != g_bridge_rx_head && !g_bridge_pending)
  {
    char c = (char)g_bridge_rx_ring[g_bridge_rx_tail];
    g_bridge_rx_tail = (uint8_t)((g_bridge_rx_tail + 1U) % sizeof(g_bridge_rx_ring));
    if (c == '\n')
    {
      if (!g_bridge_discard_line && g_bridge_line_length > 0U)
      {
        g_bridge_line[g_bridge_line_length] = '\0';
        Bridge_ProcessLine(now);
      }
      g_bridge_line_length = 0U;
      g_bridge_discard_line = false;
    }
    else if (c != '\r' && !g_bridge_discard_line)
    {
      if (g_bridge_line_length + 1U < sizeof(g_bridge_line))
        g_bridge_line[g_bridge_line_length++] = c;
      else g_bridge_discard_line = true;
    }
  }
  if (g_bridge_seen_traffic &&
      (now - g_bridge_last_valid_tick >= BRIDGE_HEARTBEAT_TIMEOUT_MS))
  {
    g_bridge_seen_traffic = false;
    if (g_smart_light_controller.override != SMART_LIGHT_OVERRIDE_AUTO)
    {
      SmartLightController_SetOverride(&g_smart_light_controller,
                                        SMART_LIGHT_OVERRIDE_AUTO, now);
      Bridge_ApplyLoad(now);
      g_bridge_status_due = true;
    }
  }
  if ((now - g_bridge_last_telemetry_tick >= BRIDGE_TELEMETRY_INTERVAL_MS) ||
      g_bridge_status_due)
  {
    if (!g_bridge_pending)
    {
      static const char *states[] = {"IDLE", "LIGHT_ON", "OPTICAL_SETTLE", "REMOTE_OVERRIDE"};
      static const char *modes[] = {"AUTO", "ON", "OFF"};
      uint32_t hold = 0U;
      if (g_smart_light_controller.state == SMART_LIGHT_STATE_LIGHT_ON)
      {
        uint32_t elapsed = now - g_smart_light_controller.last_obstacle_presence_tick_ms;
        if (elapsed < g_smart_light_controller.hold_duration_ms)
          hold = (g_smart_light_controller.hold_duration_ms - elapsed + 999U) / 1000U;
      }
      char status[BRIDGE_TX_CAPACITY];
      (void)snprintf(status, sizeof(status),
                     "STAT,STATE=%s,LDR=%u,DARK=%u,IR=%u,HOLD=%lu,LAMP=%u,OV=%s\n",
                     states[g_smart_light_controller.state], g_ldr_filtered_adc,
                     g_ambient_darkness_active ? 1U : 0U,
                     g_obstacle_presence_active ? 1U : 0U,
                     (unsigned long)hold, g_load_energized ? 1U : 0U,
                     modes[g_smart_light_controller.override]);
      Bridge_Queue(status);
      g_bridge_status_due = false;
      g_bridge_last_telemetry_tick = now;
    }
  }
  Bridge_SendPending();
}

/* Read an averaged 12-bit sample from KY-018 LDR on ADC1_IN0 (PA0). */
static HAL_StatusTypeDef LdrSensor_ReadAveraged(uint16_t *out_adc)
{
  uint32_t sum = 0U;

  for (uint32_t i = 0U; i < LDR_SAMPLE_COUNT; i++)
  {
    if (HAL_ADC_Start(&hadc1) != HAL_OK)
    {
      return HAL_ERROR;
    }

    HAL_StatusTypeDef status = HAL_ADC_PollForConversion(&hadc1, LDR_ADC_TIMEOUT_MS);
    if (status != HAL_OK)
    {
      (void)HAL_ADC_Stop(&hadc1);
      return status;
    }

    sum += HAL_ADC_GetValue(&hadc1);
    (void)HAL_ADC_Stop(&hadc1);
  }

  *out_adc = (uint16_t)(sum / LDR_SAMPLE_COUNT);
  return HAL_OK;
}

/* Reset LDR EMA smoothing and Ambient Darkness latch for fresh post-settle sampling. */
static void AmbientDarkness_ResetFilter(void)
{
  g_ambient_darkness_active = false;
  g_ldr_filter_initialized = false;
}

/* Evaluate Ambient Darkness with EMA smoothing and calibrated hysteresis; fail safe on ADC error. */
static bool AmbientDarkness_IsObserved(void)
{
  uint16_t raw_adc = 0U;
  if (LdrSensor_ReadAveraged(&raw_adc) != HAL_OK)
  {
    AmbientDarkness_ResetFilter();
    return false;
  }

  if (!g_ldr_filter_initialized)
  {
    g_ldr_filtered_adc = raw_adc;
    g_ldr_filter_initialized = true;
  }
  else
  {
    g_ldr_filtered_adc = (uint16_t)(((uint32_t)g_ldr_filtered_adc * 3U + raw_adc) / 4U);
  }

  uint16_t adc_value = g_ldr_filtered_adc;

#if LDR_DARK_WHEN_ADC_ABOVE
  if (!g_ambient_darkness_active && (adc_value >= LDR_DARK_THRESHOLD))
  {
    g_ambient_darkness_active = true;
  }
  else if (g_ambient_darkness_active &&
           (adc_value < (LDR_DARK_THRESHOLD - LDR_HYSTERESIS)))
  {
    g_ambient_darkness_active = false;
  }
#else
  if (!g_ambient_darkness_active && (adc_value <= LDR_DARK_THRESHOLD))
  {
    g_ambient_darkness_active = true;
  }
  else if (g_ambient_darkness_active &&
           (adc_value > (LDR_DARK_THRESHOLD + LDR_HYSTERESIS)))
  {
    g_ambient_darkness_active = false;
  }
#endif

  return g_ambient_darkness_active;
}

/* Sample KY-032 active-LOW input (PA1) at 10 ms with a saturating confidence filter
 * so brief HIGH carrier/comparator dropouts do not break Obstacle Presence. */
static void ObstaclePresence_Update(uint32_t now)
{
  if ((now - g_last_ir_poll_tick) < IR_POLL_INTERVAL_MS)
  {
    return;
  }
  g_last_ir_poll_tick = now;

  if (HAL_GPIO_ReadPin(IR_OBSTACLE_GPIO_Port, IR_OBSTACLE_Pin) == GPIO_PIN_RESET)
  {
    if (g_ir_confidence <= (IR_CONFIDENCE_MAX - 3U))
    {
      g_ir_confidence += 3U;
    }
    else
    {
      g_ir_confidence = IR_CONFIDENCE_MAX;
    }
  }
  else if (g_ir_confidence > 0U)
  {
    g_ir_confidence--;
  }

  if (!g_obstacle_presence_active && (g_ir_confidence >= IR_CONFIDENCE_ON_THRESHOLD))
  {
    g_obstacle_presence_active = true;
  }
  else if (g_obstacle_presence_active && (g_ir_confidence == 0U))
  {
    g_obstacle_presence_active = false;
  }
}

/* Poll sensors and apply the non-blocking automatic illumination policy. */
static void SmartLight_StepAutomaticActivation(void)
{
  uint32_t now = HAL_GetTick();
  ObstaclePresence_Update(now);

  if ((now - g_last_sensor_poll_tick) < SENSOR_POLL_INTERVAL_MS)
  {
    return;
  }
  g_last_sensor_poll_tick = now;

  if (!g_load_energized &&
      ((now - g_last_relay_switch_tick) < RELAY_SWITCH_BLANKING_MS))
  {
    return;
  }

  bool ambient_darkness = false;
  if (SmartLightController_ShouldEvaluateAmbientDarkness(
          &g_smart_light_controller, now))
  {
    ambient_darkness = AmbientDarkness_IsObserved();
  }

  SmartLightState previous_state = g_smart_light_controller.state;
  bool desired_load_energized = SmartLightController_Step(
      &g_smart_light_controller,
      now,
      ambient_darkness,
      g_obstacle_presence_active);
  if (g_smart_light_controller.state != previous_state)
  {
    g_bridge_status_due = true;
  }

  if (desired_load_energized != g_load_energized)
  {
    g_load_energized = desired_load_energized;
    g_last_relay_switch_tick = now;
    IlluminationLoad_SetEnergized(g_load_energized);
    if (!g_load_energized)
    {
      AmbientDarkness_ResetFilter();
    }
  }
}

#if CALIBRATION_TELEMETRY_ENABLED
static const char *CalibrationTelemetry_StateName(SmartLightState state)
{
  switch (state)
  {
    case SMART_LIGHT_STATE_LIGHT_ON:
      return "LIGHT_ON";
    case SMART_LIGHT_STATE_OPTICAL_SETTLE:
      return "OPTICAL_SETTLE";
    case SMART_LIGHT_STATE_IDLE:
    default:
      return "IDLE";
  }
}

/* Stream LDR/IR/FSM readings over USART2 (ST-LINK VCP) for Issue #6 calibration. */
static void CalibrationTelemetry_LogIfDue(uint32_t now)
{
  SmartLightState state = g_smart_light_controller.state;
  uint32_t interval_ms = (state == SMART_LIGHT_STATE_OPTICAL_SETTLE)
                             ? CALIBRATION_SETTLE_LOG_MS
                             : CALIBRATION_LOG_INTERVAL_MS;
  bool state_changed = (state != g_last_logged_state);

  if (!state_changed && ((now - g_last_calibration_log_tick) < interval_ms))
  {
    return;
  }

  g_last_calibration_log_tick = now;
  g_last_logged_state = state;

  uint16_t raw_adc = 0U;
  bool adc_ok = (LdrSensor_ReadAveraged(&raw_adc) == HAL_OK);

  char line[128];
  int len = snprintf(
      line,
      sizeof(line),
      "CAL,t=%lu,STATE=%s,RAW=%u,ADC_OK=%u,FILT=%u,DARK=%u,IR=%u,LAMP=%u\r\n",
      (unsigned long)now,
      CalibrationTelemetry_StateName(state),
      (unsigned int)raw_adc,
      adc_ok ? 1U : 0U,
      (unsigned int)g_ldr_filtered_adc,
      g_ambient_darkness_active ? 1U : 0U,
      g_obstacle_presence_active ? 1U : 0U,
      g_load_energized ? 1U : 0U);

  if (len > 0)
  {
    uint16_t tx_len = (len < (int)sizeof(line)) ? (uint16_t)len : (uint16_t)(sizeof(line) - 1U);
    (void)HAL_UART_Transmit(&huart2, (uint8_t *)line, tx_len, CALIBRATION_UART_TIMEOUT_MS);
  }
}
#endif
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  MX_USART1_UART_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */
  /* Keep the low-voltage illumination load de-energized on normal boot. */
  IlluminationLoad_ForceSafeOff();
  const SmartLightConfig controller_config = {
      .hold_duration_ms = HOLD_DURATION_MS,
      .optical_settle_duration_ms = OPTICAL_SETTLE_DURATION_MS,
      .qualified_trigger_event_debounce_count =
          TRIGGER_ON_DEBOUNCE_COUNT,
      .obstacle_presence_assert_debounce_count =
          OBSTACLE_PRESENCE_ASSERT_DEBOUNCE_COUNT};
  SmartLightController_Init(&g_smart_light_controller, &controller_config);
  (void)HAL_UART_Receive_IT(&huart1, &g_bridge_rx_byte, 1U);
  g_bridge_last_telemetry_tick = HAL_GetTick();
  g_last_sensor_poll_tick = g_bridge_last_telemetry_tick;
  g_last_ir_poll_tick = g_bridge_last_telemetry_tick;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    Bridge_Step(HAL_GetTick());
    SmartLight_StepAutomaticActivation();
#if CALIBRATION_TELEMETRY_ENABLED
    CalibrationTelemetry_LogIfDue(HAL_GetTick());
#endif
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_3CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, RELAY_CTRL_Pin|LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : IR_OBSTACLE_Pin */
  GPIO_InitStruct.Pin = IR_OBSTACLE_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(IR_OBSTACLE_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : RELAY_CTRL_Pin LD2_Pin */
  GPIO_InitStruct.Pin = RELAY_CTRL_Pin|LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  IlluminationLoad_ForceSafeOff();

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  GPIO_InitStruct.Pin = RELAY_CTRL_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(RELAY_CTRL_GPIO_Port, &GPIO_InitStruct);

  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
