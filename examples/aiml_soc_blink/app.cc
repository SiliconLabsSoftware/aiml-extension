/***************************************************************************//**
 * @file app.cc
 * @brief application functions.
 *******************************************************************************
 * # License
 * <b>Copyright 2022 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * The licensor of this software is Silicon Laboratories Inc. Your use of this
 * software is governed by the terms of Silicon Labs Master Software License
 * Agreement (MSLA) available at
 * www.silabs.com/about-us/legal/master-software-license-agreement. This
 * software is distributed to you in Source Code format and is governed by the
 * sections of the MSLA applicable to Source Code.
 *
 ******************************************************************************/
#include "app.h"
#include "timestamp.h"
#include "sl_ml_model_blink.h"
#include "sl_sleeptimer.h"
#include "sl_component_catalog.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#if defined(SL_CATALOG_PWM_LED0_PRESENT)
#include "sl_pwm_instances.h"
#include "sl_pwm.h"
#endif

#define TIME_DELAY_MS        50
#define INFERENCE_PER_CYCLE (1000 / TIME_DELAY_MS)

// Input scale bits of blink.tflite (`0x3cc94f5d` == 0.024573976) and its zero point.
// `k_x_q` is round(2*pi*step/20 / scale) + zero_point for step 0..19.
// A constant table keeps the model input identical on every toolchain.
#define INPUT_SCALE_BITS     0x3cc94f5du
#define INPUT_ZERO_POINT     (-128)

static const int8_t k_x_q[INFERENCE_PER_CYCLE] = {
  -128, -115, -102, -90, -77, -64, -51, -39, -26, -13,
  0, 13, 25, 38, 51, 64, 77, 89, 102, 115
};

static int count = 0;
static bool blink_model_initialized = false;

static uint32_t float_bits(float value);
static int32_t round_half_away_from_zero(float value);
static int8_t quantize_input(float value, float scale, int zero_point);
static uint8_t duty_percent(float y);
static void handle_output(timestamp& ms, float x, float y);

void app_init(void)
{
  printf("Starting ML Blink Application\n");
#if defined(SL_CATALOG_PWM_LED0_PRESENT)
  sl_pwm_start(&sl_pwm_led0);
#else
  printf("No onboard LED; waveform is printed on VCOM only\n");
#endif

  sl_status_t st = sl_ml_model_init(&sl_ml_blink_model_handle);
  if (st != SL_STATUS_OK) {
    printf("error: Failed to load model\n");
    return;
  }
  blink_model_initialized = true;
  printf("Model loaded successfully\n");
}

static uint32_t float_bits(float value)
{
  uint32_t bits;
  memcpy(&bits, &value, sizeof(bits));
  return bits;
}

// Round half away from zero. The add is split from the value so GCC and LLVM
// cannot contract it into a fused multiply-add.
static int32_t round_half_away_from_zero(float value)
{
  volatile float stored = value;
  float v = stored;
  if (v >= 0.f) {
    return (int32_t)(v + 0.5f);
  }
  return (int32_t)(v - 0.5f);
}

static int8_t quantize_input(float value, float scale, int zero_point)
{
  volatile float divided = value / scale;
  int32_t quantized = round_half_away_from_zero(divided) + zero_point;
  if (quantized > 127) {
    quantized = 127;
  }
  if (quantized < -128) {
    quantized = -128;
  }
  return (int8_t)quantized;
}

static uint8_t duty_percent(float y)
{
  volatile float shifted = y + 1.f;
  volatile float scaled = shifted * 50.f;
  int32_t duty = round_half_away_from_zero(scaled);
  if (duty < 0) {
    duty = 0;
  }
  if (duty > 100) {
    duty = 100;
  }
  return (uint8_t)duty;
}

void app_process_action(void)
{
  if (!blink_model_initialized) {
    printf("error: blink model is not initialized\n");
    return;
  }

  timestamp frame;
  frame.start();

  TfLiteTensor* input_tensor = sl_ml_blink_model_handle.input_tensor(0);
  int8_t x_quantized;
  float x;
  if ((float_bits(input_tensor->params.scale) == INPUT_SCALE_BITS)
      && (input_tensor->params.zero_point == INPUT_ZERO_POINT)) {
    x_quantized = k_x_q[count];
    volatile float centered = (float)(x_quantized - INPUT_ZERO_POINT);
    x = centered * input_tensor->params.scale;
  } else {
    // Model scale changed. Quantize in integer-rounded float instead of truncating.
    volatile float position = (float)count / (float)INFERENCE_PER_CYCLE;
    volatile float angle = position * 0x1.921fb6p+2f;
    x = angle;
    x_quantized = quantize_input(x, input_tensor->params.scale, input_tensor->params.zero_point);
  }
  input_tensor->data.int8[0] = x_quantized;

  timestamp ts;
  ts.start();
  sl_status_t inference_status = sl_ml_model_run(&sl_ml_blink_model_handle);
  ts.stop();

  if (inference_status != SL_STATUS_OK) {
    printf("error: inference failed, x=%f status=%d\n", x, (int)inference_status);
  } else {
    TfLiteTensor* output_tensor = sl_ml_blink_model_handle.output_tensor(0);
    int8_t y_quantized = output_tensor->data.int8[0];
    volatile float y_centered = (float)(y_quantized - output_tensor->params.zero_point);
    float y = y_centered * output_tensor->params.scale;

    handle_output(ts, x, y);

    count += 1;
    if (count >= INFERENCE_PER_CYCLE) {
      count = 0;
    }
  }

  // Pad the step to TIME_DELAY_MS so a slower toolchain does not stretch the fade.
  frame.stop();
  float elapsed_ms = frame.duration_ms();
  if (elapsed_ms < (float)TIME_DELAY_MS) {
    sl_sleeptimer_delay_millisecond((uint16_t)((float)TIME_DELAY_MS - elapsed_ms));
  }
}

static void handle_output(timestamp& ms, float x, float y)
{
  uint8_t pwm_percent = duty_percent(y);

  printf("x=%f y=%f (%.3f ms)\n", x, y, ms.duration_ms());
#if defined(SL_CATALOG_PWM_LED0_PRESENT)
  sl_pwm_set_duty_cycle(&sl_pwm_led0, pwm_percent);
#else
  (void)pwm_percent;
#endif
}

void HardFault_Handler(void)
{
  printf("error: HardFault\n");
  while (1)
    ;
}
