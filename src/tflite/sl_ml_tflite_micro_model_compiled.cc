/***************************************************************************/ /**
 * @file sl_ml_tflite_micro_model.cc
 * @brief Implements the embedded TensorFlow Lite Micro model lifecycle API
 * (``sl_ml_model_init``, ``sl_ml_model_run``, ``sl_ml_model_deinit``) declared in ``sl_ml_tflite_micro_model.h``.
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

#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER) \
  && (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)
#include "sl_ml_profiler_interpreter.h"
#endif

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
  , model(&profiler)
#else
  : model()
#endif
  , active_model(&model)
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
}

TfLiteTensor* sl_ml_model_handle_t::input_tensor(size_t index) const
{
  if (state != SL_ML_MODEL_STATE_READY || active_model == nullptr || !active_model->is_loaded()) {
    return nullptr;
  }
  // TFLM `input_tensor` is non-const; tensor mutation through a const handle is intentional.
  tflite::MicroInterpreter* const ip =
    const_cast<tflite::MicroInterpreter*>(active_model->interpreter());
  return (ip != nullptr) ? ip->input_tensor(index) : nullptr;
}

TfLiteTensor* sl_ml_model_handle_t::output_tensor(size_t index) const
{
  if (state != SL_ML_MODEL_STATE_READY || active_model == nullptr || !active_model->is_loaded()) {
    return nullptr;
  }
  // TFLM `output_tensor` is non-const; tensor mutation through a const handle is intentional.
  tflite::MicroInterpreter* const ip =
    const_cast<tflite::MicroInterpreter*>(active_model->interpreter());
  return (ip != nullptr) ? ip->output_tensor(index) : nullptr;
}

sl_status_t sl_ml_model_init(sl_ml_model_handle_t* handle)
{
  if (handle == nullptr || handle->active_model == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  if (handle->state == SL_ML_MODEL_STATE_READY && handle->active_model->is_loaded()) {
    return SL_STATUS_OK;
  }

#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER) \
  && (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)
  if (handle->active_model->is_loaded()) {
    handle->state = SL_ML_MODEL_STATE_READY;
    return SL_STATUS_OK;
  }
  if (!sl_ml_profiler_tflm_load_dynamic(handle->model)) {
    handle->state = SL_ML_MODEL_STATE_FAILED;
    return SL_STATUS_FAIL;
  }
  handle->state = SL_ML_MODEL_STATE_READY;
  return SL_STATUS_OK;
#endif

  if (handle->flatbuffer == nullptr || handle->opcode_resolver == nullptr
      || handle->buffer_sizes == nullptr || handle->buffers == nullptr
      || handle->flatbuffer_length <= 0 || handle->buffer_count <= 0) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  if (handle->model.is_loaded()) {
    handle->state = SL_ML_MODEL_STATE_READY;
    return SL_STATUS_OK;
  }

  ::npu_toolkit::register_tflite_micro_accelerator();
  const bool load_succeeded = handle->active_model->load(
    handle->flatbuffer,
    handle->opcode_resolver,
    handle->buffers,
    handle->buffer_sizes,
    static_cast<int>(handle->buffer_count)
  );
  handle->state = load_succeeded ? SL_ML_MODEL_STATE_READY : SL_ML_MODEL_STATE_FAILED;
  return load_succeeded ? SL_STATUS_OK : SL_STATUS_FAIL;
}

sl_status_t sl_ml_model_run(sl_ml_model_handle_t* handle)
{
  if (handle == nullptr || handle->active_model == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (handle->state != SL_ML_MODEL_STATE_READY || !handle->active_model->is_loaded()) {
    return SL_STATUS_NOT_INITIALIZED;
  }
  const bool invoke_succeeded = handle->active_model->invoke();
  if (!invoke_succeeded) {
    handle->state = SL_ML_MODEL_STATE_FAILED;
  }
  return invoke_succeeded ? SL_STATUS_OK : SL_STATUS_FAIL;
}

sl_status_t sl_ml_model_deinit(sl_ml_model_handle_t* handle)
{
  if (handle == nullptr || handle->active_model == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (handle->state == SL_ML_MODEL_STATE_UNINITIALIZED || !handle->active_model->is_loaded()) {
    return SL_STATUS_NOT_INITIALIZED;
  }
  handle->active_model->unload();
  handle->state = SL_ML_MODEL_STATE_UNINITIALIZED;
  return SL_STATUS_OK;
}
