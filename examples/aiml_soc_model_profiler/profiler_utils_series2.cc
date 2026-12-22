/***************************************************************************//**
 * @file profiler_utils_series2.cc
 * @brief Series 2 model profiler utilities.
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
#include "profiler_utils.h"
#include <new>

#include "sl_clock_manager.h"
#include "sl_ml_model_soc_model_profiler.h"
#include "sl_status.h"

namespace {
class ProfilerTfliteMicroModel : public npu_toolkit::TfliteMicroModel {
public:
  explicit ProfilerTfliteMicroModel(tflite::MicroProfilerInterface *profiler)
    : profiler_(profiler)
  {
  }

  /***************************************************************************//**
   * @brief Create the Series 2 TFLM interpreter with profiler callbacks.
   *
   * @return Pointer to the interpreter constructed in the model wrapper storage.
   ******************************************************************************/
  tflite::MicroInterpreter *create_interpreter() override
  {
    return new (_interpreter_buffer) SLMicroInterpreter(
      flatbuffer_model(),
      *ops_resolver(),
      allocator(),
      nullptr,
      profiler_);
  }

private:
  tflite::MicroProfilerInterface *profiler_;
};

ProfilerTfliteMicroModel *profiler_model = nullptr;
} // namespace

/***************************************************************************//**
 * @brief Get the Series 2 CPU clock frequency.
 *
 * @return CPU clock frequency in hertz.
 ******************************************************************************/
uint32_t sl_ml_model_profiler_cpu_frequency(void)
{
  uint32_t freq_hz = 0U;

  if (sl_clock_manager_get_clock_branch_frequency(SL_CLOCK_BRANCH_HCLK,
                                                  &freq_hz) != SL_STATUS_OK) {
    return 0U;
  }
  return freq_hz;
}

/***************************************************************************//**
 * @brief Get the TensorFlow Lite model from the generated Series 2 handle.
 *
 * @return Pointer to the generated TensorFlow Lite model.
 ******************************************************************************/
const tflite::Model *sl_ml_model_profiler_model(void)
{
  return tflite::GetModel(sl_ml_soc_model_profiler_model_handle.flatbuffer);
}

/***************************************************************************//**
 * @brief Load the generated model through the Series 2 NPU Toolkit wrapper.
 *
 * @param[in] model TensorFlow Lite model; unused because the generated handle
 *   supplies the model flatbuffer.
 * @param[in] profiler Profiler attached to the created interpreter.
 * @param[out] arena_size Total generated model buffer size in bytes.
 *
 * @return `true` when model loading succeeds; otherwise `false`.
 ******************************************************************************/
bool sl_ml_model_profiler_load_model(
  const tflite::Model *model,
  tflite::MicroProfilerInterface *profiler,
  size_t *arena_size)
{
  (void)model;
  if (profiler == nullptr || arena_size == nullptr) {
    return false;
  }

  *arena_size = 0U;
  for (int32_t i = 0; i < sl_ml_soc_model_profiler_model_handle.buffer_count; ++i) {
    if (sl_ml_soc_model_profiler_model_handle.buffer_sizes[i] > 0) {
      *arena_size += static_cast<size_t>(
        sl_ml_soc_model_profiler_model_handle.buffer_sizes[i]);
    }
  }

  static ProfilerTfliteMicroModel model_wrapper(profiler);
  profiler_model = &model_wrapper;
  sl_ml_soc_model_profiler_model_handle.active_model = profiler_model;

  return sl_ml_model_init(&sl_ml_soc_model_profiler_model_handle)
         == SL_STATUS_OK;
}

/***************************************************************************//**
 * @brief Get the active Series 2 profiler interpreter.
 *
 * @return Pointer to the interpreter, or `nullptr` before model loading.
 ******************************************************************************/
SLMicroInterpreter *sl_ml_model_profiler_interpreter(void)
{
  if (profiler_model == nullptr) {
    return nullptr;
  }
  return static_cast<SLMicroInterpreter *>(profiler_model->interpreter());
}

bool sl_ml_model_profiler_run_model(void)
{
  return sl_ml_model_run(&sl_ml_soc_model_profiler_model_handle)
         == SL_STATUS_OK;
}
