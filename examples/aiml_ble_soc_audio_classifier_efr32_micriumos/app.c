/***************************************************************************//**
 * @file
 * @brief Top level application functions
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
#include <stdio.h>
#include "app.h"
#include "ble_audio_classifier.h"
#include "sl_bluetooth.h"

/***************************************************************************//**
 * Initialize application.
 ******************************************************************************/
void app_init(void)
{
  ble_audio_classifier_init();

#if defined(SL_CATALOG_BLUETOOTH_ON_DEMAND_START_PRESENT)
  sl_status_t sc = sl_bt_system_start_bluetooth();
  if (sc != SL_STATUS_OK) {
    printf("Failed to start Bluetooth stack, err:%lu\n", (unsigned long)sc);
  }
#endif
}
