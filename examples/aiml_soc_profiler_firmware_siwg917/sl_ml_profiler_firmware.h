/***************************************************************************//**
 * @file sl_ml_profiler_firmware.h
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
#ifndef SL_ML_PROFILER_FIRMWARE_H
#define SL_ML_PROFILER_FIRMWARE_H

#include "sl_status.h"

#ifdef __cplusplus
extern "C" {
#endif

/***************************************************************************//**
 * Load and initialize the profiler model.
 *
 * @return `SL_STATUS_OK` on success.
 ******************************************************************************/
sl_status_t ml_profiler_firmware_init(void);

/***************************************************************************//**
 * Fill the input tensor and run one inference.
 *
 * @return `SL_STATUS_OK` on success.
 ******************************************************************************/
sl_status_t ml_profiler_firmware_process_action(void);

#ifdef __cplusplus
}
#endif

#endif // SL_ML_PROFILER_FIRMWARE_H
