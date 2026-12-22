/***************************************************************************//**
 * @file model_profiler.h
 * @brief TFLM model profiler header.
 *******************************************************************************
 * # License
 * <b>Copyright 2026 Silicon Laboratories Inc. www.silabs.com</b>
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
#ifndef MODEL_PROFILER_H
#define MODEL_PROFILER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/***************************************************************************//**
 * @brief Return M4 SoC core clock frequency in Hz (`system_clocks.soc_clock`).
 ******************************************************************************/
uint32_t model_profiler_get_cpu_clock_frequency_hz(void);

bool model_profiler_init(void);
void model_profiler_process_action(void);

#ifdef __cplusplus
}
#endif

#endif  // MODEL_PROFILER_H
