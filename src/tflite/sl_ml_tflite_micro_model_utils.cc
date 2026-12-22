/***************************************************************************/ /**
 * @file sl_ml_tflite_micro_model_utils.cc
 * @brief Implements shared tensor I/O helpers declared in
 * `sl_ml_tflite_micro_model.h`.
 *
 * Backend lifecycle and handle construction/accessors are implemented in the
 * selected backend source. This file is compiled for both backends.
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

#include <cmath>
#include <cstring>

#include "sl_component_catalog.h"

namespace {

constexpr float kProbabilityEpsilon = 1e-3f;
constexpr float kProbabilitySumTolerance = 0.05f;

size_t sl_ml_tensor_element_count(const TfLiteTensor* tensor)
{
  if (tensor == nullptr || tensor->dims == nullptr || tensor->dims->size <= 0) {
    return 0;
  }
  size_t count = 1;
  for (int i = 0; i < tensor->dims->size; ++i) {
    const int dim = tensor->dims->data[i];
    if (dim <= 0) {
      return 0;
    }
    count *= static_cast<size_t>(dim);
  }
  return count;
}

tflite::MicroInterpreter* sl_ml_interpreter(const sl_ml_model_handle_t* handle)
{
  if (handle == nullptr) {
    return nullptr;
  }
#if defined(SL_CATALOG_TENSORFLOW_LITE_MICRO_PRESENT)
  if (handle->state != SL_ML_MODEL_STATE_READY || handle->interpreter == nullptr) {
    return nullptr;
  }
  return handle->interpreter;
#else
  if (!handle->model.is_loaded()) {
    return nullptr;
  }
  // TFLM accessors are non-const; read-only helpers may still need a mutable interpreter.
  return const_cast<tflite::MicroInterpreter*>(handle->model.interpreter());
#endif
}

bool sl_ml_dequantize_element(const TfLiteTensor* tensor, size_t index, float* value)
{
  if (tensor == nullptr || value == nullptr || tensor->data.raw == nullptr) {
    return false;
  }

  const float scale = tensor->params.scale;
  const int32_t zero_point = tensor->params.zero_point;

  switch (tensor->type) {
    case kTfLiteFloat32:
      *value = tensor->data.f[index];
      return true;
    case kTfLiteInt8:
      *value = (static_cast<int32_t>(tensor->data.int8[index]) - zero_point) * scale;
      return true;
    case kTfLiteUInt8:
      *value = (static_cast<int32_t>(tensor->data.uint8[index]) - zero_point) * scale;
      return true;
    case kTfLiteInt16:
      *value = (static_cast<int32_t>(tensor->data.i16[index]) - zero_point) * scale;
      return true;
    default:
      return false;
  }
}

bool sl_ml_looks_like_probabilities(const float* values, size_t count)
{
  float sum = 0.f;
  for (size_t i = 0; i < count; ++i) {
    if (values[i] < -kProbabilityEpsilon || values[i] > 1.f + kProbabilityEpsilon) {
      return false;
    }
    sum += values[i];
  }
  return fabsf(sum - 1.f) <= kProbabilitySumTolerance;
}

void sl_ml_softmax_inplace(float* values, size_t count)
{
  float max_value = values[0];
  for (size_t i = 1; i < count; ++i) {
    if (values[i] > max_value) {
      max_value = values[i];
    }
  }

  float sum = 0.f;
  for (size_t i = 0; i < count; ++i) {
    values[i] = expf(values[i] - max_value);
    sum += values[i];
  }

  if (sum <= 0.f) {
    const float uniform = 1.f / static_cast<float>(count);
    for (size_t i = 0; i < count; ++i) {
      values[i] = uniform;
    }
    return;
  }

  for (size_t i = 0; i < count; ++i) {
    values[i] /= sum;
  }
}

} // namespace

sl_status_t sl_ml_model_inputs_size(const sl_ml_model_handle_t* handle, size_t* size)
{
  if (handle == nullptr || size == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  tflite::MicroInterpreter* const ip = sl_ml_interpreter(handle);
  if (ip == nullptr) {
    return SL_STATUS_NOT_INITIALIZED;
  }
  *size = ip->inputs_size();
  return SL_STATUS_OK;
}

sl_status_t sl_ml_model_outputs_size(const sl_ml_model_handle_t* handle, size_t* size)
{
  if (handle == nullptr || size == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  tflite::MicroInterpreter* const ip = sl_ml_interpreter(handle);
  if (ip == nullptr) {
    return SL_STATUS_NOT_INITIALIZED;
  }
  *size = ip->outputs_size();
  return SL_STATUS_OK;
}

sl_status_t sl_ml_model_input_tensor(const sl_ml_model_handle_t* handle,
                                     size_t index,
                                     TfLiteTensor** tensor)
{
  if (handle == nullptr || tensor == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  tflite::MicroInterpreter* const ip = sl_ml_interpreter(handle);
  if (ip == nullptr) {
    return SL_STATUS_NOT_INITIALIZED;
  }
  if (index >= ip->inputs_size()) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  *tensor = ip->input_tensor(index);
  return *tensor == nullptr ? SL_STATUS_FAIL : SL_STATUS_OK;
}

sl_status_t sl_ml_model_output_tensor(const sl_ml_model_handle_t* handle,
                                      size_t index,
                                      TfLiteTensor** tensor)
{
  if (handle == nullptr || tensor == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  tflite::MicroInterpreter* const ip = sl_ml_interpreter(handle);
  if (ip == nullptr) {
    return SL_STATUS_NOT_INITIALIZED;
  }
  if (index >= ip->outputs_size()) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  *tensor = ip->output_tensor(index);
  return *tensor == nullptr ? SL_STATUS_FAIL : SL_STATUS_OK;
}

sl_status_t sl_ml_model_get_input(const sl_ml_model_handle_t* handle,
                                  size_t index,
                                  TfLiteTensor** tensor)
{
  return sl_ml_model_input_tensor(handle, index, tensor);
}

sl_status_t sl_ml_model_get_output(const sl_ml_model_handle_t* handle,
                                   size_t index,
                                   TfLiteTensor** tensor)
{
  return sl_ml_model_output_tensor(handle, index, tensor);
}

sl_status_t sl_ml_model_set_input(sl_ml_model_handle_t* handle,
                                  size_t index,
                                  const void* buffer,
                                  size_t length)
{
  if (handle == nullptr || buffer == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (sl_ml_interpreter(handle) == nullptr) {
    return SL_STATUS_NOT_INITIALIZED;
  }

  TfLiteTensor* tensor = nullptr;
  const sl_status_t tensor_status = sl_ml_model_input_tensor(handle, index, &tensor);
  if (tensor_status != SL_STATUS_OK) {
    return tensor_status;
  }
  if (tensor->data.raw == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (length != static_cast<size_t>(tensor->bytes)) {
    return SL_STATUS_WOULD_OVERFLOW;
  }

  std::memcpy(tensor->data.raw, buffer, length);
  return SL_STATUS_OK;
}

sl_status_t sl_ml_model_copy_output(const sl_ml_model_handle_t* handle,
                                    size_t index,
                                    void* buffer,
                                    size_t length)
{
  if (handle == nullptr || buffer == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (sl_ml_interpreter(handle) == nullptr) {
    return SL_STATUS_NOT_INITIALIZED;
  }

  TfLiteTensor* tensor = nullptr;
  const sl_status_t tensor_status = sl_ml_model_output_tensor(handle, index, &tensor);
  if (tensor_status != SL_STATUS_OK) {
    return tensor_status;
  }
  if (tensor->data.raw == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (length != static_cast<size_t>(tensor->bytes)) {
    return SL_STATUS_WOULD_OVERFLOW;
  }

  std::memcpy(buffer, tensor->data.raw, length);
  return SL_STATUS_OK;
}

sl_status_t sl_ml_model_get_probabilities(const sl_ml_model_handle_t* handle,
                                          size_t out_idx,
                                          float* out,
                                          size_t out_count)
{
  if (handle == nullptr || out == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (sl_ml_interpreter(handle) == nullptr) {
    return SL_STATUS_NOT_INITIALIZED;
  }

  TfLiteTensor* tensor = nullptr;
  const sl_status_t tensor_status = sl_ml_model_output_tensor(handle, out_idx, &tensor);
  if (tensor_status != SL_STATUS_OK) {
    return tensor_status;
  }
  if (tensor->data.raw == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  const size_t element_count = sl_ml_tensor_element_count(tensor);
  if (element_count == 0) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (out_count != element_count) {
    return SL_STATUS_WOULD_OVERFLOW;
  }

  for (size_t i = 0; i < element_count; ++i) {
    if (!sl_ml_dequantize_element(tensor, i, &out[i])) {
      return SL_STATUS_INVALID_CONFIGURATION;
    }
  }

  if (!sl_ml_looks_like_probabilities(out, element_count)) {
    sl_ml_softmax_inplace(out, element_count);
  }
  return SL_STATUS_OK;
}

sl_status_t sl_ml_model_get_arena_size(const sl_ml_model_handle_t* handle, size_t* size)
{
  if (handle == nullptr || size == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (handle->buffer_count < 0) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  if (handle->buffer_count > 0 && handle->buffer_sizes == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  size_t total = 0;
  for (int32_t i = 0; i < handle->buffer_count; ++i) {
    if (handle->buffer_sizes[i] < 0) {
      return SL_STATUS_INVALID_PARAMETER;
    }
    total += static_cast<size_t>(handle->buffer_sizes[i]);
  }
  *size = total;
  return SL_STATUS_OK;
}
