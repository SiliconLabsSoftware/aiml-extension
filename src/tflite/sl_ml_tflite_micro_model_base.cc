/***************************************************************************/ /**
 * @file
 * @brief Standalone TFLM model lifecycle (`sl_ml_model_init` / `run` / `deinit`).
 *
 * Generic Series 3 API for any app that does not define ``SL_ML_MODEL_PROFILER``.
 * When ``ml_profiler`` is present, interpreter construction with ``SilabsProfiler``
 * is delegated to the profiler component; invoke / tensors stay here.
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

#include "sl_ml_tflite_micro_model.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

#include "sl_tflite_micro_init.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_profiler_interface.h"
#include "tensorflow/lite/schema/schema_generated.h"

#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER)
#include "sl_ml_profiler_interpreter.h"
#endif

namespace {
#if !defined(SL_ML_MODEL_PROFILER)
bool sl_ml_arena_is_aligned(const uint8_t* ptr, int32_t alignment)
{
  if (alignment <= 0) {
    return false;
  }
  const uintptr_t address = reinterpret_cast<uintptr_t>(ptr);
  const uintptr_t align = static_cast<uintptr_t>(alignment);
  return (address % align) == 0U;
}
#endif

void sl_ml_handle_destroy_interpreter(sl_ml_model_handle_t* handle)
{
  if (handle == nullptr || handle->interpreter == nullptr) {
    return;
  }
#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER)
  sl_ml_profiler_tflm_unload(handle);
#elif !defined(SL_ML_MODEL_PROFILER)
  handle->interpreter->~MicroInterpreter();
#endif
  handle->interpreter = nullptr;
}

void sl_ml_handle_clear_runtime(sl_ml_model_handle_t* handle)
{
  sl_ml_handle_destroy_interpreter(handle);
  if (handle->arena_allocation_base != nullptr) {
    std::free(handle->arena_allocation_base);
    handle->arena_allocation_base = nullptr;
    handle->owned_arena_buffers[0] = nullptr;
    handle->owned_arena_buffer_sizes[0] = 0;
  }
  handle->tflite_model = nullptr;
  handle->arena = nullptr;
  handle->arena_size = 0;
  handle->arena_used_bytes = 0;
  handle->inputs_count = 0;
  handle->outputs_count = 0;
  handle->state = SL_ML_MODEL_STATE_UNINITIALIZED;
  std::memset(handle->interpreter_storage, 0, sizeof(handle->interpreter_storage));
}

#if !defined(SL_ML_MODEL_PROFILER)
sl_status_t sl_ml_ensure_tensor_arena(sl_ml_model_handle_t* handle)
{
  if (handle->model_buffer_alignment <= 0) {
    handle->model_buffer_alignment = 4;
  }

  const bool has_buffer_metadata =
    handle->buffers != nullptr && handle->buffer_sizes != nullptr;
  uint8_t* const declared_arena = has_buffer_metadata ? handle->buffers[0] : nullptr;
  const int32_t declared_arena_size = has_buffer_metadata ? handle->buffer_sizes[0] : 0;

  // sml-compile Series 3: `buffer_sizes[0] == -1` and `buffers[0] == nullptr` defer arena sizing to init.
  const bool use_static_arena = declared_arena != nullptr && declared_arena_size > 0;
  if (use_static_arena) {
    if (!sl_ml_arena_is_aligned(declared_arena, handle->model_buffer_alignment)) {
      return SL_STATUS_INVALID_PARAMETER;
    }
    return SL_STATUS_OK;
  }

  if (declared_arena != nullptr && declared_arena_size == 0) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  const tflite::Model* const model = tflite::GetModel(handle->flatbuffer);
  if (model == nullptr || model->version() != TFLITE_SCHEMA_VERSION) {
    return SL_STATUS_FAIL;
  }

  tflite::MicroProfilerInterface* profiler = nullptr;
#if defined(SL_ML_ENABLE_SILABS_PROFILER)
  profiler = &handle->profiler;
#endif

  size_t estimated_size = 0U;
  if (sl_tflite_micro_estimate_arena_size(model,
                                          *handle->opcode_resolver,
                                          &estimated_size,
                                          false,
                                          profiler) != SL_STATUS_OK
      || estimated_size == 0U) {
    return SL_STATUS_FAIL;
  }

  uint8_t* tensor_arena = nullptr;
  uint8_t* const allocation_base =
    sl_tflite_micro_allocate_tensor_arena(estimated_size, &tensor_arena);
  if (allocation_base == nullptr || tensor_arena == nullptr) {
    return SL_STATUS_FAIL;
  }

  handle->arena_allocation_base = allocation_base;
  handle->owned_arena_buffers[0] = tensor_arena;
  handle->owned_arena_buffer_sizes[0] = static_cast<int32_t>(estimated_size);
  handle->buffers = handle->owned_arena_buffers;
  handle->buffer_sizes = handle->owned_arena_buffer_sizes;
  return SL_STATUS_OK;
}
#endif
} // namespace

/***************************************************************************//**
 * @brief
 *    Load the model flatbuffer and construct a standalone `MicroInterpreter`.
 *
 * @details
 *    Series 3 (`SL_ML_TFLITE_MICRO`) path: uses a single static tensor arena in
 *    `buffers[0]`, validates the flatbuffer schema version, then placement-news
 *    a `tflite::MicroInterpreter` into `handle->interpreter_storage` and runs
 *    `AllocateTensors()`.
 *
 *    If `handle->state` is already `SL_ML_MODEL_STATE_READY`, returns
 *    `SL_STATUS_OK` without re-initializing. To reload, call
 *    `sl_ml_model_deinit` first.
 *
 * @param[in] handle
 *    Model handle with `flatbuffer` and `opcode_resolver` set. `buffer_count`
 *    must be 1. When `buffers[0]` is NULL or `buffer_sizes[0]` is negative
 *    (sml-compile unset sentinel, typically `-1`), the tensor arena is estimated
 *    via `sl_tflite_micro_estimate_arena_size()` and heap-allocated; otherwise the
 *    arena must be sized and aligned to `model_buffer_alignment`.
 *
 * @retval SL_STATUS_OK Model is ready (or was already ready).
 * @retval SL_STATUS_INVALID_PARAMETER Missing/invalid handle fields, or
 *    `buffer_count` is not 1, or the arena is misaligned.
 * @retval SL_STATUS_FAIL Unsupported schema version or `AllocateTensors()`
 *    failed; `handle->state` is then `SL_ML_MODEL_STATE_FAILED`.
 ******************************************************************************/
sl_status_t sl_ml_model_init(sl_ml_model_handle_t* handle)
{
  if (handle == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }

#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER)
#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)
  if (handle->state == SL_ML_MODEL_STATE_READY) {
    return SL_STATUS_OK;
  }
  if (!sl_ml_profiler_tflm_load_dynamic(*handle)) {
    return SL_STATUS_FAIL;
  }
  return SL_STATUS_OK;
#endif
#endif

  if (handle->flatbuffer == nullptr || handle->opcode_resolver == nullptr
      || handle->flatbuffer_length <= 0) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  if (handle->buffer_count <= 0) {
    handle->buffer_count = 1;
  }

  if (handle->buffer_count != 1) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  if (handle->state == SL_ML_MODEL_STATE_READY) {
    return SL_STATUS_OK;
  }

#if !defined(SL_ML_MODEL_PROFILER)
  sl_ml_handle_clear_runtime(handle);

  const sl_status_t arena_status = sl_ml_ensure_tensor_arena(handle);
  if (arena_status != SL_STATUS_OK) {
    return arena_status;
  }
#endif

#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER)
  if (!sl_ml_profiler_tflm_load(handle, handle->flatbuffer)) {
    sl_ml_handle_clear_runtime(handle);
    return SL_STATUS_FAIL;
  }
  return SL_STATUS_OK;
#else
  uint8_t* const arena = handle->buffers[0];
  const int32_t arena_size = handle->buffer_sizes[0];

  const tflite::Model* const model = tflite::GetModel(handle->flatbuffer);
  if (model == nullptr || model->version() != TFLITE_SCHEMA_VERSION) {
    sl_ml_handle_clear_runtime(handle);
    return SL_STATUS_FAIL;
  }

#if defined(SL_ML_MODEL_PROFILER)
  tflite::MicroInterpreter* const interpreter = handle->interpreter;
#else
  tflite::MicroInterpreter* const interpreter =
    new (handle->interpreter_storage) tflite::MicroInterpreter(model,
                                                               *handle->opcode_resolver,
                                                               arena,
                                                               static_cast<size_t>(arena_size));
  handle->interpreter = interpreter;
#endif
  if (interpreter == nullptr || interpreter->AllocateTensors() != kTfLiteOk) {
    sl_ml_handle_clear_runtime(handle);
    return SL_STATUS_FAIL;
  }

  handle->tflite_model = model;
  handle->arena = arena;
  handle->arena_size = static_cast<size_t>(arena_size);
  handle->arena_used_bytes = interpreter->arena_used_bytes();
  handle->inputs_count = interpreter->inputs_size();
  handle->outputs_count = interpreter->outputs_size();
  handle->state = SL_ML_MODEL_STATE_READY;
  return SL_STATUS_OK;
#endif
}

/***************************************************************************//**
 * @brief
 *    Run one inference pass on a ready standalone model handle.
 *
 * @details
 *    Requires `handle->state == SL_ML_MODEL_STATE_READY`. Leaves state at
 *    `SL_ML_MODEL_STATE_READY` on success, or sets `SL_ML_MODEL_STATE_FAILED`
 *    on failure.
 *
 * @param[in] handle
 *    Pointer to a model handle previously initialized with `sl_ml_model_init`.
 *
 * @retval SL_STATUS_OK Inference completed successfully.
 * @retval SL_STATUS_INVALID_PARAMETER @p handle is NULL.
 * @retval SL_STATUS_NOT_INITIALIZED Handle is not in the ready state.
 * @retval SL_STATUS_FAIL `MicroInterpreter::Invoke()` failed.
 ******************************************************************************/
sl_status_t sl_ml_model_run(sl_ml_model_handle_t* handle)
{
  if (handle == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (handle->state != SL_ML_MODEL_STATE_READY || handle->interpreter == nullptr) {
    return SL_STATUS_NOT_INITIALIZED;
  }
  const TfLiteStatus status = handle->interpreter->Invoke();
  if (status != kTfLiteOk) {
    handle->state = SL_ML_MODEL_STATE_FAILED;
    return SL_STATUS_FAIL;
  }
  return SL_STATUS_OK;
}

/***************************************************************************//**
 * @brief
 *    Destroy the interpreter and clear runtime fields on @p handle.
 *
 * @details
 *    Explicitly destroys the placement-new `MicroInterpreter` and resets arena
 *    metadata and tensor counts. Leaves flatbuffer / resolver / buffer pointers
 *    intact so the handle can be re-initialized with `sl_ml_model_init`.
 *
 * @param[in] handle
 *    Pointer to the model handle to unload; must not be NULL.
 *
 * @retval SL_STATUS_OK Interpreter resources were released.
 * @retval SL_STATUS_INVALID_PARAMETER @p handle is NULL.
 * @retval SL_STATUS_NOT_INITIALIZED Handle was already
 *    `SL_ML_MODEL_STATE_UNINITIALIZED`.
 ******************************************************************************/
sl_status_t sl_ml_model_deinit(sl_ml_model_handle_t* handle)
{
  if (handle == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (handle->state == SL_ML_MODEL_STATE_UNINITIALIZED) {
    return SL_STATUS_NOT_INITIALIZED;
  }

  sl_ml_handle_clear_runtime(handle);
  return SL_STATUS_OK;
}

sl_ml_model_handle_t::sl_ml_model_handle_t(const uint8_t* flatbuffer,
                                           int flatbuffer_length,
                                           const tflite::MicroOpResolver* opcode_resolver,
                                           uint8_t** buffers,
                                           const int32_t* buffer_sizes,
                                           int32_t buffer_count,
                                           int32_t model_buffer_alignment,
                                           const char** model_buffer_sections)
#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER)
  : profiler()
  , interpreter(nullptr)
#else
  : interpreter(nullptr)
#endif
  , tflite_model(nullptr)
  , arena(nullptr)
  , arena_size(0)
  , arena_allocation_base(nullptr)
  , owned_arena_buffers { nullptr }
  , owned_arena_buffer_sizes { 0 }
  , arena_used_bytes(0)
  , inputs_count(0)
  , outputs_count(0)
  , state(SL_ML_MODEL_STATE_UNINITIALIZED)
  , flatbuffer(flatbuffer)
  , flatbuffer_length(flatbuffer_length)
  , opcode_resolver(opcode_resolver)
  , buffers(buffers)
  , buffer_sizes(buffer_sizes)
  , buffer_count(buffer_count)
  , model_buffer_alignment(model_buffer_alignment)
  , model_buffer_sections(model_buffer_sections)
{
  std::memset(interpreter_storage, 0, sizeof(interpreter_storage));
}

TfLiteTensor* sl_ml_model_handle_t::input_tensor(size_t index) const
{
  if (state != SL_ML_MODEL_STATE_READY || interpreter == nullptr || index >= inputs_count) {
    return nullptr;
  }
  return interpreter->input_tensor(index);
}

TfLiteTensor* sl_ml_model_handle_t::output_tensor(size_t index) const
{
  if (state != SL_ML_MODEL_STATE_READY || interpreter == nullptr || index >= outputs_count) {
    return nullptr;
  }
  return interpreter->output_tensor(index);
}
