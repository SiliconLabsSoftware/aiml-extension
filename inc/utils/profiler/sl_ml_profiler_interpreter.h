/***************************************************************************/ /**
 * @file sl_ml_profiler_interpreter.h
 * @brief Umbrella include — pulls in the profiler TFLM headers for the active build.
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
#ifndef SL_ML_PROFILER_INTERPRETER_H
#define SL_ML_PROFILER_INTERPRETER_H

#include "sl_ml_profiler_tflm.h"

#if defined(SL_COMPONENT_CATALOG_PRESENT)
#include "sl_component_catalog.h"
#endif

#if defined(SL_CATALOG_ML_PROFILER_TFLM_BASE_PRESENT)
#include "sl_ml_profiler_tflm_base.h"
#elif defined(SL_CATALOG_ML_PROFILER_TFLM_NTK_PRESENT)
#include "sl_ml_profiler_tflm_ntk.h"
#endif

#endif // SL_ML_PROFILER_INTERPRETER_H
