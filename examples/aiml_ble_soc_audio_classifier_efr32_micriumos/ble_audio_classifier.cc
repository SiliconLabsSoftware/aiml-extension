/***************************************************************************//**
 * @file
 * @brief BLE audio classifier application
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
#include "os.h"
#include "sl_power_manager.h"
#include "sl_status.h"
#include "sl_led.h"
#include "sl_simple_led_instances.h"
#include "ble_audio_classifier.h"
#include "recognize_commands.h"
#include "config/audio_classifier_config.h"

#include "sl_fe_audio.h"
#include "sl_fe_audio_instances.h"
#include "sl_component_catalog.h"
#include "sl_sleeptimer.h"
#include "tflite_micro_model.hpp"
#include <cmath>
#include <cinttypes>
#include <cstdio>

#include "sl_ml_model_keyword_spotting_pacman_v3.h"
#include "sl_ml_keyword_spotting_pacman_v3_config.h"
#define BLE_AUDIO_CLASSIFIER_MODEL_HANDLE sl_ml_keyword_spotting_pacman_v3_model_handle

#if SL_SIMPLE_LED_COUNT < 2
  #error "Sample application requires two leds"
#endif

// Activity LED: require some confidence before class-change can extend activity,
// otherwise int8 argmax flicker toggles (previous_result != result) every frame.
static constexpr uint8_t kActivityLedClassChangeMinScore = 70;

using namespace npu_toolkit;

static RecognizeCommands *command_recognizer = nullptr;

static OS_TCB tcb;
static CPU_STK stack[TASK_STACK_SIZE];
static OS_FLAG_GRP classifier_flag_grp;
static OS_FLAGS classifier_running_flag = 0x01;

static int32_t detected_timeout = 0;
static int32_t activity_timestamp = 0;
static int32_t activity_toggle_timestamp = 0;
static uint8_t previous_score = 0;
static int32_t previous_score_timestamp = 0;
static int previous_result = 0;

int category_count = 0;
static BleAudioClassifierDetectionCallback detection_callback = nullptr;

static void ble_audio_classifier_task(void *arg);
static void handle_result(int32_t current_time, int result, uint8_t score, bool is_new_command);
static sl_status_t run_inference(void);
static sl_status_t process_output(void);

static sl_status_t run_inference(void)
{
  sl_status_t status =
      sl_ml_audio_feature_generation_fill_tensor(BLE_AUDIO_CLASSIFIER_MODEL_HANDLE.input_tensor(0));
  if (status != SL_STATUS_OK) {
    return SL_STATUS_FAIL;
  }
  if (sl_ml_model_run(&BLE_AUDIO_CLASSIFIER_MODEL_HANDLE) != SL_STATUS_OK) {
    return SL_STATUS_FAIL;
  }

  return SL_STATUS_OK;
}

static sl_status_t process_output(void)
{
  uint8_t result = 0;
  uint8_t score = 0;
  bool is_new_command = false;
  uint32_t current_time_stamp;
  sl_status_t status = SL_STATUS_OK;

  current_time_stamp = sl_sleeptimer_tick_to_ms(sl_sleeptimer_get_tick_count());

  TfLiteStatus process_status = command_recognizer->ProcessLatestResults(
      BLE_AUDIO_CLASSIFIER_MODEL_HANDLE.output_tensor(0),
      current_time_stamp,
      &result,
      &score,
      &is_new_command);

  if (process_status == kTfLiteOk) {
    handle_result((int32_t)current_time_stamp, result, score, is_new_command);
  } else {
    status = SL_STATUS_FAIL;
  }

  return status;
}

void ble_audio_classifier_init(void)
{
  RTOS_ERR err;

  char flag_grp_name[] = "ble_audio_classifier";
  OSFlagCreate(&classifier_flag_grp,
               flag_grp_name,
               (OS_FLAGS)0,
               &err);
  EFM_ASSERT((RTOS_ERR_CODE_GET(err) == RTOS_ERR_NONE));

  char task_name[] = "ble audio classifier";
  OSTaskCreate(&tcb,
               task_name,
               ble_audio_classifier_task,
               DEF_NULL,
               TASK_PRIORITY,
               &stack[0],
               (TASK_STACK_SIZE / 10u),
               TASK_STACK_SIZE,
               0u,
               0u,
               DEF_NULL,
               (OS_OPT_TASK_STK_CLR),
               &err);

  EFM_ASSERT((RTOS_ERR_CODE_GET(err) == RTOS_ERR_NONE));
}

void ble_audio_classifier_start(void)
{
  RTOS_ERR err;

  printf("Starting audio classifier\n");
  OSFlagPost(&classifier_flag_grp,
             classifier_running_flag,
             OS_OPT_POST_FLAG_SET,
             &err);
  EFM_ASSERT((RTOS_ERR_CODE_GET(err) == RTOS_ERR_NONE));
}

void ble_audio_classifier_stop(void)
{
  RTOS_ERR err;

  printf("Stopping audio classifier\n");
  OSFlagPost(&classifier_flag_grp,
             classifier_running_flag,
             OS_OPT_POST_FLAG_CLR,
             &err);
  EFM_ASSERT((RTOS_ERR_CODE_GET(err) == RTOS_ERR_NONE));
  sl_led_turn_off(&DETECTION_LED);
  sl_led_turn_off(&ACTIVITY_LED);
}

void ble_audio_classifier_set_detection_callback(BleAudioClassifierDetectionCallback callback)
{
  detection_callback = callback;
}

void ble_audio_classifier_task(void *arg)
{
  RTOS_ERR err;
  OS_FLAGS flags;
  (void)arg;

  printf("BLE Audio Classifier\r\n");

  printf("Loading model\n");
  if (sl_ml_model_init(&BLE_AUDIO_CLASSIFIER_MODEL_HANDLE) != SL_STATUS_OK) {
    printf("Failed to load model\n");
    while (1)
      ;
  }

  if (sl_ml_audio_feature_generation_init(&sl_fe_mic_primary_audio_config) != SL_STATUS_OK) {
    printf("Failed to init audio feature generator\n");
    while (1)
      ;
  }

  static RecognizeCommands static_recognizer(
      static_cast<int32_t>(sl_post_wake_audio_config.average_window_duration_ms),
      static_cast<uint8_t>(sl_post_wake_audio_config.detection_threshold[0]),
      static_cast<int32_t>(sl_post_wake_audio_config.suppression_ms),
      static_cast<int32_t>(sl_post_wake_audio_config.minimum_count),
      sl_post_wake_audio_config.ignore_underscore_labels);
  command_recognizer = &static_recognizer;

  const TfLiteTensor* input = BLE_AUDIO_CLASSIFIER_MODEL_HANDLE.input_tensor(0);
  const TfLiteTensor* output = BLE_AUDIO_CLASSIFIER_MODEL_HANDLE.output_tensor(0);

  if ((output->dims->size == 2) && (output->dims->data[0] == 1)) {
    category_count = output->dims->data[1];
  } else {
    printf("ERROR: Invalid output tensor shape\n"
           "expecting an output tensor of shape [1,x]\n"
           "where x is the number of classification results\n");
    while (1)
      ;
  }

  if (category_count !=
      static_cast<int>(sl_ml_keyword_spotting_pacman_v3_model_params.num_classes)) {
    printf("WARNING: Number of categories(%d) is not equal to the number of labels(%zu).\n"
           "Check parameters.model.classes in pacmanv3.mlconf.\n",
           category_count,
           sl_ml_keyword_spotting_pacman_v3_model_params.num_classes);
  }

  if ((input->type != kTfLiteInt8) || (output->type != kTfLiteInt8)) {
    if ((input->type != kTfLiteInt8 && input->type != kTfLiteUInt16 && input->type != kTfLiteFloat32)
        || (output->type != kTfLiteInt8 && output->type != kTfLiteFloat32)) {
      printf("ERROR: Invalid input/output tensor type.\n");
      while (1)
        ;
    }
    printf("NOTE: Model uses non-int8 tensors; continuing.\n");
  }

  sl_power_manager_add_em_requirement(SL_POWER_MANAGER_EM1);

  printf("NOTE: Audio classification will start when a bluetooth client connects\n");

  while (1) {
    flags = OSFlagPend(&classifier_flag_grp,
                       classifier_running_flag,
                       0,
                       OS_OPT_PEND_FLAG_SET_ANY | OS_OPT_PEND_BLOCKING,
                       DEF_NULL,
                       &err);
    EFM_ASSERT((RTOS_ERR_CODE_GET(err) == RTOS_ERR_NONE));

    if ((flags & classifier_running_flag) == 0) {
      continue;
    }

    OSTimeDlyHMSM(0, 0, 0,
                  static_cast<uint32_t>(sl_post_wake_audio_config.inference_interval_ms),
                  OS_OPT_TIME_PERIODIC, &err);
    EFM_ASSERT((RTOS_ERR_CODE_GET(err) == RTOS_ERR_NONE));

    sl_ml_audio_feature_generation_update_features();
    run_inference();
    process_output();
  }
}

static void handle_result(int32_t current_time, int result, uint8_t score, bool is_new_command)
{
  const char *label = get_category_label(result);

  if (is_new_command) {
    if (sl_post_wake_audio_config.suppression_ms <= 1) {
      sl_ml_audio_feature_generation_reset();
    }

    printf("Detected class=%d label=%s score=%" PRIu8 " @%" PRId32 "ms\n",
           result, label, score, current_time);

    if (detection_callback != nullptr) {
      detection_callback((uint8_t)result, score);
    }

    sl_led_turn_on(&DETECTION_LED);
    sl_led_turn_off(&ACTIVITY_LED);
    activity_timestamp = 0;
    detected_timeout = current_time + static_cast<int32_t>(sl_post_wake_audio_config.suppression_ms);
  } else if (detected_timeout != 0 && current_time >= detected_timeout) {
    detected_timeout = 0;
    previous_score = score;
    previous_result = result;
    previous_score_timestamp = current_time;
    sl_led_turn_off(&DETECTION_LED);
  }

  if (detected_timeout == 0) {
    if (previous_score == 0) {
      previous_result = result;
      previous_score = score;
      previous_score_timestamp = current_time;
      return;
    }

    const int32_t time_delta = current_time - previous_score_timestamp;
    const int8_t score_delta = (int8_t)(score - previous_score);
    const float diff =
      (time_delta > 0) ? std::fabs(static_cast<float>(score_delta)) / time_delta : 0.0f;

    previous_score = score;
    previous_score_timestamp = current_time;

    const bool meaningful_class_change =
        (previous_result != result) && (score >= kActivityLedClassChangeMinScore);
    if (diff >= sl_post_wake_audio_config.sensitivity || meaningful_class_change) {
      previous_result = result;
      activity_timestamp = current_time + 500;
    } else if (current_time >= activity_timestamp) {
      activity_timestamp = 0;
      sl_led_turn_off(&ACTIVITY_LED);
    }

    if (activity_timestamp != 0) {
      if (current_time - activity_toggle_timestamp >= 100) {
        activity_toggle_timestamp = current_time;
        sl_led_toggle(&ACTIVITY_LED);
      }
    }
  }
}

const char *get_category_label(int index)
{
  if ((index >= 0) && (index < category_count)) {
    return sl_ml_keyword_spotting_pacman_v3_model_params.classes[index];
  } else {
    return "?";
  }
}
