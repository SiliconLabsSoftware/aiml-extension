/***************************************************************************//**
 * @file
 * @brief Top level application functions
 *******************************************************************************
 * # License
 * <b>Copyright 2025 Silicon Laboratories Inc. www.silabs.com</b>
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

#include <cstdio>

#include "sl_ml_profiler_config.h"
#include "sl_ml_profiler_firmware.h"

static bool init_success = false;

/***************************************************************************//**
 * Initialize application.
 ******************************************************************************/
void app_init(void)
{
  printf("ML profiler firmware starting\r\n");
#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG == 1)
  printf("Note: SL_ML_ENABLE_PROFILER_DEBUG_MSG=1 sends stats on debug channel, not VCOM text\r\n");
#endif

  init_success = (ml_profiler_firmware_init() == SL_STATUS_OK);
  if (!init_success) {
    printf("ML profiler firmware init failed\r\n");
  }
}

/***************************************************************************//**
 * App ticking function.
 ******************************************************************************/
void app_process_action(void)
{
  if (!init_success) {
    return;
  }

  (void)ml_profiler_firmware_process_action();
}
