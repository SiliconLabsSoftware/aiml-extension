/***************************************************************************//**
 * @file profiler_utils_series3.cc
 * @brief Series 3 model profiler utilities.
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
#include "sl_tflite_micro_init.h"

namespace {
static_assert(sizeof(SLMicroInterpreter) == sizeof(tflite::MicroInterpreter),
              "SLMicroInterpreter must fit in the model handle interpreter storage");

sl_ml_model_handle_t *model_handle = &sl_ml_soc_model_profiler_model_handle;
} // namespace

/***************************************************************************//**
 * @brief Get the Series 3 CPU clock frequency.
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
 * @brief Get the TensorFlow Lite model from the initialized Series 3 handle.
 *
 * @return Pointer set by @ref sl_ml_model_init, or `nullptr` before load.
 ******************************************************************************/
const tflite::Model *sl_ml_model_profiler_model(void)
{
  if (model_handle->state != SL_ML_MODEL_STATE_READY
      || model_handle->tflite_model == nullptr) {
    return nullptr;
  }
  return model_handle->tflite_model;
}

/***************************************************************************//**
 * @brief Initialize the Series 3 model handle and attach the custom profiler.
 *
 * @param[in] model Unused on Series 3; @ref sl_ml_model_init sets `tflite_model`.
 * @param[in] profiler Profiler attached to the created interpreter.
 * @param[out] arena_size Dynamically allocated tensor arena size in bytes.
 *
 * @return `true` when model loading and tensor allocation succeed; otherwise
 *   `false`.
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

  const tflite::Model *const tflite_model = tflite::GetModel(model_handle->flatbuffer);
  if (tflite_model == nullptr || tflite_model->version() != TFLITE_SCHEMA_VERSION
      || model_handle->opcode_resolver == nullptr || model_handle->buffer_count != 1) {
    return false;
  }

  uint8_t *tensor_arena = nullptr;
  size_t tensor_arena_size = 0U;
  const int32_t declared_arena_size =
    (model_handle->buffers != nullptr && model_handle->buffer_sizes != nullptr)
    ? model_handle->buffer_sizes[0] : 0;
  if (model_handle->buffers != nullptr && model_handle->buffer_sizes != nullptr
      && model_handle->buffers[0] != nullptr && declared_arena_size > 0) {
    tensor_arena = model_handle->buffers[0];
    tensor_arena_size = static_cast<size_t>(declared_arena_size);
  } else if (sl_tflite_micro_estimate_arena_size(tflite_model, *model_handle->opcode_resolver,
                                                 &tensor_arena_size, false, profiler)
             != SL_STATUS_OK) {
    return false;
  } else {
    model_handle->arena_allocation_base =
      sl_tflite_micro_allocate_tensor_arena(tensor_arena_size, &tensor_arena);
    if (model_handle->arena_allocation_base == nullptr) {
      return false;
    }
    model_handle->owned_arena_buffers[0] = tensor_arena;
    model_handle->owned_arena_buffer_sizes[0] = static_cast<int32_t>(tensor_arena_size);
    model_handle->buffers = model_handle->owned_arena_buffers;
    model_handle->buffer_sizes = model_handle->owned_arena_buffer_sizes;
  }

  model_handle->arena = tensor_arena;
  model_handle->arena_size = tensor_arena_size;
  model_handle->interpreter = new (model_handle->interpreter_storage) SLMicroInterpreter(
    tflite_model, *model_handle->opcode_resolver, tensor_arena, tensor_arena_size, nullptr, profiler);

  if (sl_ml_model_init(model_handle) != SL_STATUS_OK) {
    return false;
  }

  *arena_size = model_handle->arena_size;
  return true;
}

/***************************************************************************//**
 * @brief Get the active Series 3 profiler interpreter from the model handle.
 *
 * @return Pointer to the interpreter, or `nullptr` before model loading.
 ******************************************************************************/
SLMicroInterpreter *sl_ml_model_profiler_interpreter(void)
{
  return static_cast<SLMicroInterpreter *>(model_handle->interpreter);
}

bool sl_ml_model_profiler_run_model(void)
{
  return sl_ml_model_run(model_handle) == SL_STATUS_OK;
}
