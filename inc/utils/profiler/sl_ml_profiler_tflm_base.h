/***************************************************************************/ /**
 * @file sl_ml_profiler_tflm_base.h
 * @brief TFLM profiler interpreter declarations for the active `ml_profiler_tflm` implementation.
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
#ifndef SL_ML_PROFILER_TFLM_BASE_H
#define SL_ML_PROFILER_TFLM_BASE_H

#include "sl_ml_profiler_tflm.h"

// C++ standard library
#include <cstddef>
#include <cstdint>

// TensorFlow Lite Micro
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_profiler_interface.h"

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */
/**
 * @brief `MicroInterpreter` subtype that exposes eval tensors during `Invoke()`.
 */
class SLMicroInterpreter : public tflite::MicroInterpreter {
public:
  using MicroInterpreter::MicroInterpreter;

  /**
   * @brief Return eval tensor @p tensor_id via `TfLiteContext`.
   *
   * @details
   *    Uses the context `GetEvalTensor` callback so greedy memory planning
   *    (`preserve_all_tensors` false) is supported. `GetTensor()` requires the
   *    linear planner and is not used here.
   *
   * @param[in] tensor_id
   *    Zero-based eval tensor index in the interpreter.
   *
   * @return
   *    Pointer to the eval tensor, or `nullptr` when the id is invalid.
   */
  const TfLiteEvalTensor* GetEvalTensor(int tensor_id) const
  {
    TfLiteContext* ctx = const_cast<TfLiteContext*>(&context());
    return ctx->GetEvalTensor(ctx, tensor_id);
  }
};
/** @endcond */

struct sl_ml_model_handle_t;

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */

bool sl_ml_profiler_tflm_load(sl_ml_model_handle_t* handle, const void* flatbuffer);

void sl_ml_profiler_tflm_unload(sl_ml_model_handle_t* handle);

bool sli_ml_profiler_tflm_resolve_current_op(const tflite::Model* model,
                                            SLMicroInterpreter* interpreter,
                                            uint16_t operator_index,
                                            const tflite::Operator** op,
                                            tflite::BuiltinOperator* builtin_code);

/** @endcond */

#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1) || defined(DOXYGEN)

/***************************************************************************//**
 * @brief
 *    Load a model from `SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR` into @p handle.
 *
 * @ingroup ml_profiler_tflm
 *
 * @details
 *    Allocates or binds profiler tensor arenas, then wires the profiler TFLM interpreter.
 *    Requires a valid TFL3 header at the configured flash address (see @ref ml_profiler_config).
 *
 * @param[in,out] handle
 *    Profiler model handle to populate.
 *
 * @return
 *    `true` when the flatbuffer is valid and load succeeds.
 ******************************************************************************/
bool sl_ml_profiler_tflm_load_dynamic(sl_ml_model_handle_t& handle);

#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

#endif // SL_ML_PROFILER_TFLM_BASE_H
