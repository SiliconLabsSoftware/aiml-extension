/***************************************************************************//**
 * @file profiler_utils.h
 * @brief Platform-specific model profiler utilities.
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
#ifndef PROFILER_UTILS_H
#define PROFILER_UTILS_H

#include <cstddef>
#include <cstdint>

#include "sl_ml_tflite_micro_model.h"

class SLMicroInterpreter : public tflite::MicroInterpreter {
public:
  using MicroInterpreter::MicroInterpreter;

  /***************************************************************************//**
   * @brief Get an evaluation tensor from the interpreter context.
   *
   * @param[in] tensor_id Tensor index in the model graph.
   *
   * @return Pointer to the evaluation tensor.
   ******************************************************************************/
  const TfLiteEvalTensor *GetEvalTensor(int tensor_id) const
  {
    const TfLiteContext &ctx = context();
    return ctx.GetEvalTensor(&ctx, tensor_id);
  }
};

/***************************************************************************//**
 * @brief Get the platform CPU clock frequency (HCLK via clock manager).
 *
 * @return CPU clock frequency in hertz, or zero when lookup fails.
 ******************************************************************************/
uint32_t sl_ml_model_profiler_cpu_frequency(void);

/***************************************************************************//**
 * @brief Get the TensorFlow Lite model from the generated model handle.
 *
 * @return Pointer to the model, or `nullptr` when unavailable.
 ******************************************************************************/
const tflite::Model *sl_ml_model_profiler_model(void);

/***************************************************************************//**
 * @brief Load the model using the platform-specific runtime.
 *
 * @param[in] model TensorFlow Lite model to load.
 * @param[in] profiler Profiler attached to the created interpreter.
 * @param[out] arena_size Allocated tensor arena size in bytes.
 *
 * @return `true` when the model was loaded successfully; otherwise `false`.
 ******************************************************************************/
bool sl_ml_model_profiler_load_model(
  const tflite::Model *model,
  tflite::MicroProfilerInterface *profiler,
  size_t *arena_size);

/***************************************************************************//**
 * @brief Get the active profiler interpreter.
 *
 * @return Pointer to the active interpreter, or `nullptr` before model loading.
 ******************************************************************************/
SLMicroInterpreter *sl_ml_model_profiler_interpreter(void);

/***************************************************************************//**
 * @brief Invoke the model through the generated model handle.
 *
 * @return `true` when model invocation succeeds; otherwise `false`.
 ******************************************************************************/
bool sl_ml_model_profiler_run_model(void);

#endif // PROFILER_UTILS_H
