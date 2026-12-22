/***************************************************************************/ /**
 * @file sl_ml_profiler_tflm_ntk.h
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
#ifndef SL_ML_PROFILER_TFLM_NTK_H
#define SL_ML_PROFILER_TFLM_NTK_H

#include "sl_ml_profiler_tflm.h"

// TensorFlow Lite Micro (compiled-model stack)
#define private public
#define protected public
#include "micro_interpreter.h"
#undef private
#undef protected
#include "tensorflow/lite/micro/micro_profiler_interface.h"
#include "compiled_model/tflite_micro_model_helper.hpp"
#include "tflite_micro_model.hpp"

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */
/**
 * @brief `MicroInterpreter` subtype that exposes eval tensors via `TfLiteContext`.
 */
class SLMicroInterpreter : public tflite::MicroInterpreter {
public:
  using MicroInterpreter::MicroInterpreter;

  /**
   * @brief Return eval tensor @p tensor_id from the interpreter `TfLiteContext`.
   *
   * @param[in] tensor_id
   *    Zero-based eval tensor index in the interpreter context.
   *
   * @return
   *    Pointer to the eval tensor, or `nullptr` when the id is invalid.
   */
  const TfLiteEvalTensor* GetEvalTensor(int tensor_id) const
  {
    const TfLiteContext& ctx = context();
    return ctx.GetEvalTensor(&ctx, tensor_id);
  }
};

/**
 * @brief `TfliteMicroModel` subtype that builds an `SLMicroInterpreter` for profiling.
 */
class SLTfliteMicroModel : public npu_toolkit::TfliteMicroModel {
public:
  using npu_toolkit::TfliteMicroModel::TfliteMicroModel;

  /**
   * @brief Construct a model wrapper that builds profiler-aware interpreters.
   *
   * @param[in] profiler
   *    Profiler instance receiving `BeginEvent` / `EndEvent` callbacks; may be NULL until load.
   */
  explicit SLTfliteMicroModel(sl::ml::SilabsProfiler* profiler)
    : _custom_profiler(profiler) {}

  /**
   * @brief
   *    Placement-new `SLMicroInterpreter` with profiler hooks into `_interpreter_buffer`.
   *
   * @return
   *    Pointer to the interpreter stored in `_interpreter_buffer`.
   */
  tflite::MicroInterpreter* create_interpreter() override;

private:
  sl::ml::SilabsProfiler* _custom_profiler;
};

using SLProfilerMicroModel = SLTfliteMicroModel;
/** @endcond */

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */
bool sli_ml_profiler_tflm_resolve_current_op(const tflite::Model* model,
                                            SLMicroInterpreter* interpreter,
                                            uint16_t operator_index,
                                            const tflite::Operator** op,
                                            tflite::BuiltinOperator* builtin_code);
/** @endcond */

// Dynamic model load
#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1) || defined(DOXYGEN)

#ifndef SL_ML_PROFILER_API_DEPRECATED
#if defined(__GNUC__) || defined(__clang__) || defined(__ICCARM__)
#define SL_ML_PROFILER_API_DEPRECATED(msg) __attribute__((deprecated(msg)))
#else
#define SL_ML_PROFILER_API_DEPRECATED(msg)
#endif
#endif

/***************************************************************************//**
 * @brief
 *    Load a model from the profiler debug flash region into @p model.
 *
 * @ingroup ml_profiler_tflm
 *
 * @details
 *    Sizes buffers from the compiled memory plan or static BSS arenas and calls
 *    `TfliteMicroModel::load`. Requires a valid TFL3 header (see @ref ml_profiler_config).
 *
 * @param[in,out] model
 *    Profiler wrapper model; populated on success.
 *
 * @return
 *    `true` when `load` succeeds.
 ******************************************************************************/
bool sl_ml_profiler_tflm_load_dynamic(SLTfliteMicroModel& model);

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */
SL_ML_PROFILER_API_DEPRECATED(
  "load_dynamic_tflite_micro_model() is deprecated since EdgeML SDK 3.1.0; use sl_ml_profiler_tflm_load_dynamic() instead")
bool load_dynamic_tflite_micro_model(SLTfliteMicroModel& model);
/** @endcond */

#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

#endif // SL_ML_PROFILER_TFLM_NTK_H
