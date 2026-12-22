/***************************************************************************/ /**
 * @file sl_ml_tflite_micro_model.h
 * @brief Embedded TensorFlow Lite Micro model handle, lifecycle API (init, run, deinit) and additive I/O helpers.
 *
 * Lifecycle lives in the `tensorflow_lite_micro` component
 * (`src/tflite/sl_ml_tflite_micro_model_base.cc`, Series 3 / vanilla TFLM) and
 * the `sl_runtime_tflm` component
 * (`src/tflite/sl_ml_tflite_micro_model_compiled.cc`, Series 2 / SiWx917 NTK).
 * Shared tensor I/O helpers live in `src/tflite/sl_ml_tflite_micro_model_utils.cc`
 * (compiled into both components).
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

#pragma once

#include <cstddef>
#include "sl_status.h"
#include "sl_component_catalog.h"
#include "em_device.h"
#if defined(SL_CATALOG_TENSORFLOW_LITE_MICRO_PRESENT)
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_op_resolver.h"
#include "tensorflow/lite/schema/schema_generated.h"
#else
#include "tflite_micro_model.hpp"
#endif

#include "tensorflow/lite/micro/micro_profiler_interface.h"

#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER)
#include "sl_ml_silabs_profiler.h"
#endif

/***************************************************************************//**
 * @defgroup ml_tflite_micro_model Machine Learning model APIs and structures
 * @brief Model handle structure and init/run/deinit functions for embedded
 *        TensorFlow Lite Micro models.
 * @{
 ******************************************************************************/

/**
 * @brief Lifecycle state of a model handle.
 */
typedef enum {
  SL_ML_MODEL_STATE_UNINITIALIZED = 0,
  SL_ML_MODEL_STATE_READY,
  SL_ML_MODEL_STATE_FAILED,
} sl_ml_model_state_t;

/**
 * @struct sl_ml_model_handle_t
 * @details
 * ### Model Handle Structure
 *
 * Runtime context for one TensorFlow Lite Micro model on an embedded target. Instantiate one
 * handle per deployed model. This API is for general applications (not only profiler firmware);
 * apps that define ``SL_ML_MODEL_PROFILER`` use a separate path.
 *
 * The handle holds the serialized model flatbuffer (`flatbuffer`), operator resolver
 * (`opcode_resolver`), and tensor arena memory (`buffers` and `buffer_sizes`). On Series 3
 * (`tflite_micro`), interpreter state lives in `interpreter_storage` (optional
 * ``SilabsProfiler`` when `ml_profiler` is enabled). On compiler, the embedded wrapper is
 * `TfliteMicroModel` or `SLTfliteMicroModel`. Call @ref sl_ml_model_init before inference.
 */
struct sl_ml_model_handle_t {
#if defined(SL_CATALOG_TENSORFLOW_LITE_MICRO_PRESENT)
#if defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER)
  /** Optional; used when `ml_profiler` is present. Interpreter still lives below. */
  sl::ml::SilabsProfiler profiler;
  alignas(alignof(SLMicroInterpreter)) uint8_t
  interpreter_storage[sizeof(SLMicroInterpreter)];
#else
  alignas(alignof(tflite::MicroInterpreter)) uint8_t
  interpreter_storage[sizeof(tflite::MicroInterpreter)];
#endif
  /** Non-null while a `MicroInterpreter` is constructed in `interpreter_storage`. */
  tflite::MicroInterpreter* interpreter;
  const tflite::Model* tflite_model;
  uint8_t* arena;
  size_t arena_size;
  /** Malloc base when the tensor arena was allocated in @ref sl_ml_model_init. */
  uint8_t* arena_allocation_base;
  /** Populated when init estimates and allocates the tensor arena. */
  uint8_t* owned_arena_buffers[1];
  int32_t owned_arena_buffer_sizes[1];
  /** Filled after a successful `AllocateTensors()`. */
  size_t arena_used_bytes;
  size_t inputs_count;
  size_t outputs_count;
  /** Lifecycle state; @ref SL_ML_MODEL_STATE_UNINITIALIZED until @ref sl_ml_model_init succeeds. */
#elif defined(SL_ML_ENABLE_SILABS_PROFILER) && !defined(SL_ML_MODEL_PROFILER)
  /** Profiler instance used for collecting runtime performance metrics. */
  sl::ml::SilabsProfiler profiler;

  /** Model instance with profiler support, wired to @c profiler above. */
  SLTfliteMicroModel model;
  SLTfliteMicroModel* active_model;
  /** Lifecycle state; @ref SL_ML_MODEL_STATE_UNINITIALIZED until init succeeds. */
#else
  /** Embedded TFLM interpreter; default-constructed until @ref sl_ml_model_init succeeds. */
  npu_toolkit::TfliteMicroModel model;
  npu_toolkit::TfliteMicroModel* active_model;
  /** Lifecycle state; @ref SL_ML_MODEL_STATE_UNINITIALIZED until init succeeds. */
#endif

  /**Model State enum which checks the state of the Handle*/
  sl_ml_model_state_t state;
  /** Pointer to the serialized model flatbuffer. */
  const uint8_t* flatbuffer;

  /** Length of @c flatbuffer in bytes. */
  int flatbuffer_length;

  /** Operator resolver that registers kernels required by the model. */
  const tflite::MicroOpResolver* opcode_resolver;

  /** Pointers to tensor arena buffers; parallel to @c buffer_sizes. */
  uint8_t** buffers;

  /** Size in bytes of each buffer in @c buffers. */
  const int32_t* buffer_sizes;

  /** Number of entries in @c buffers and @c buffer_sizes. */
  int32_t buffer_count;

  /** Byte alignment required for each tensor arena buffer (typically 4). */
  int32_t model_buffer_alignment;

  /** Linker section name for each buffer slot; parallel to @c buffers. May be NULL. */
  const char** model_buffer_sections;

  /**
   * @brief Return the input tensor at @p index.
   *
   * @details The model must be loaded successfully (@ref sl_ml_model_init).
   *
   * @param[in] index
   *    Zero-based input tensor index (0 to @c num_inputs - 1).
   *
   * @return
   *    Pointer to the input @c TfLiteTensor, or NULL if the model is not loaded, @p index is
   *    invalid, or the interpreter is unavailable.
   */
  TfLiteTensor* input_tensor(size_t index) const;

  /**
   * @brief Return the output tensor at @p index.
   *
   * @details The model must be loaded successfully (@ref sl_ml_model_init).
   *
   * @param[in] index
   *    Zero-based output tensor index (0 to @c num_outputs - 1).
   *
   * @return
   *    Pointer to the output @c TfLiteTensor, or NULL if the model is not loaded, @p index is
   *    invalid, or the interpreter is unavailable.
   */
  TfLiteTensor* output_tensor(size_t index) const;

  /**
   * @brief Initialize a model handle with flatbuffer, resolver, and tensor-buffer metadata.
   *
   * @details Default-constructs the embedded interpreter wrapper (and profiler when enabled).
   *    Call @ref sl_ml_model_init before @ref sl_ml_model_run.
   *
   * @param[in] flatbuffer
   *    Pointer to the serialized model flatbuffer; must not be NULL.
   * @param[in] flatbuffer_length
   *    Length of @p flatbuffer in bytes; must be greater than zero.
   * @param[in] opcode_resolver
   *    Operator resolver for kernels used by the model; must not be NULL.
   * @param[in] buffers
   *    Array of tensor arena buffers; must not be NULL.
   * @param[in] buffer_sizes
   *    Size in bytes of each buffer in @p buffers; must not be NULL.
   * @param[in] buffer_count
   *    Number of elements in @p buffers and @p buffer_sizes; must be greater than zero.
   * @param[in] model_buffer_alignment
   *    Required byte alignment for each tensor arena buffer (typically 4).
   * @param[in] model_buffer_sections
   *    Linker section name for each buffer slot; parallel to @p buffers. May be NULL.
   */
  sl_ml_model_handle_t(const uint8_t* flatbuffer,
                       int flatbuffer_length,
                       const tflite::MicroOpResolver* opcode_resolver,
                       uint8_t** buffers,
                       const int32_t* buffer_sizes,
                       int32_t buffer_count,
                       int32_t model_buffer_alignment,
                       const char** model_buffer_sections);
};

/***************************************************************************//**
 * @brief
 *    Load the model flatbuffer and initialize the interpreter for inference.
 *
 * @details
 *    If the model is already loaded, returns @ref SL_STATUS_OK without reloading the flatbuffer.
 *
 *    When `ml_profiler` is enabled and `SL_ML_ENABLE_DYNAMIC_MODEL_LOAD` is 1, loads the model
 *    from `SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR` instead of @c flatbuffer in @p handle.
 *
 *    To reload the same @p handle, call @ref sl_ml_model_deinit first, then @ref sl_ml_model_init.
 *
 * @param[in] handle
 *    Pointer to an initialized handle structure; must not be NULL. @c flatbuffer and
 *    @c opcode_resolver are required. When @c buffers is NULL or @c buffers[0] is NULL,
 *    the tensor arena is estimated and heap-allocated during init.
 *
 * @retval SL_STATUS_OK The model loaded successfully, or was already loaded.
 * @retval SL_STATUS_INVALID_PARAMETER @p handle, @c flatbuffer, @c opcode_resolver, @c buffers, or
 *    @c buffer_sizes is NULL, or @c flatbuffer_length or @c buffer_count is not positive.
 * @retval SL_STATUS_FAIL Interpreter setup or tensor allocation failed.
 *
 * @return
 *    @c sl_status_t indicating whether the model loaded successfully.
 ******************************************************************************/
sl_status_t sl_ml_model_init(sl_ml_model_handle_t* handle);

/***************************************************************************//**
 * @brief
 *    Run one inference pass on a loaded model.
 *
 * @param[in] handle
 *    Pointer to a loaded model handle; must not be NULL.
 *
 * @retval SL_STATUS_OK Inference completed successfully.
 * @retval SL_STATUS_INVALID_PARAMETER @p handle is NULL.
 * @retval SL_STATUS_NOT_INITIALIZED @ref sl_ml_model_init did not complete successfully, or
 *    @ref sl_ml_model_deinit has already been called.
 * @retval SL_STATUS_FAIL The TFLM @c invoke() call failed.
 *
 * @return
 *    @c sl_status_t indicating whether inference completed successfully.
 ******************************************************************************/
sl_status_t sl_ml_model_run(sl_ml_model_handle_t* handle);

/***************************************************************************//**
 * @brief
 *    Unload the model and release interpreter resources held by @p handle.
 *
 * @param[in] handle
 *    Pointer to the model handle to unload; must not be NULL.
 *
 * @retval SL_STATUS_OK The model was loaded and has been unloaded.
 * @retval SL_STATUS_NOT_INITIALIZED The model was not loaded; @c unload() is not invoked.
 * @retval SL_STATUS_INVALID_PARAMETER @p handle is NULL.
 *
 * @return
 *    @c sl_status_t indicating whether the model was unloaded successfully.
 ******************************************************************************/
sl_status_t sl_ml_model_deinit(sl_ml_model_handle_t* handle);

/***************************************************************************//**
 * @brief
 *    Write the interpreter input tensor count to @p size.
 *
 * @param[in] handle
 *    Pointer to a loaded model handle; must not be NULL.
 * @param[out] size
 *    Receives the input count on success; must not be NULL.
 *
 * @retval SL_STATUS_OK Count written to @p size (may be zero).
 * @retval SL_STATUS_INVALID_PARAMETER @p handle or @p size is NULL.
 * @retval SL_STATUS_NOT_INITIALIZED Model is not loaded.
 ******************************************************************************/
sl_status_t sl_ml_model_inputs_size(const sl_ml_model_handle_t* handle, size_t* size);

/***************************************************************************//**
 * @brief
 *    Write the interpreter output tensor count to @p size.
 *
 * @param[in] handle
 *    Pointer to a loaded model handle; must not be NULL.
 * @param[out] size
 *    Receives the output count on success; must not be NULL.
 *
 * @retval SL_STATUS_OK Count written to @p size (may be zero).
 * @retval SL_STATUS_INVALID_PARAMETER @p handle or @p size is NULL.
 * @retval SL_STATUS_NOT_INITIALIZED Model is not loaded.
 ******************************************************************************/
sl_status_t sl_ml_model_outputs_size(const sl_ml_model_handle_t* handle, size_t* size);

/***************************************************************************//**
 * @brief
 *    Write input tensor @p index to @p tensor.
 *
 * @param[in] handle
 *    Pointer to a loaded model handle; must not be NULL.
 * @param[in] index
 *    Zero-based input tensor index.
 * @param[out] tensor
 *    Receives the input `TfLiteTensor` pointer on success; must not be NULL.
 *
 * @retval SL_STATUS_OK Tensor pointer written to @p tensor.
 * @retval SL_STATUS_INVALID_PARAMETER @p handle or @p tensor is NULL, or @p index
 *    is out of range.
 * @retval SL_STATUS_NOT_INITIALIZED Model is not loaded.
 * @retval SL_STATUS_FAIL Interpreter returned a NULL tensor pointer.
 ******************************************************************************/
sl_status_t sl_ml_model_input_tensor(const sl_ml_model_handle_t* handle,
                                     size_t index,
                                     TfLiteTensor** tensor);

/***************************************************************************//**
 * @brief
 *    Write output tensor @p index to @p tensor.
 *
 * @param[in] handle
 *    Pointer to a loaded model handle; must not be NULL.
 * @param[in] index
 *    Zero-based output tensor index.
 * @param[out] tensor
 *    Receives the output `TfLiteTensor` pointer on success; must not be NULL.
 *
 * @retval SL_STATUS_OK Tensor pointer written to @p tensor.
 * @retval SL_STATUS_INVALID_PARAMETER @p handle or @p tensor is NULL, or @p index
 *    is out of range.
 * @retval SL_STATUS_NOT_INITIALIZED Model is not loaded.
 * @retval SL_STATUS_FAIL Interpreter returned a NULL tensor pointer.
 ******************************************************************************/
sl_status_t sl_ml_model_output_tensor(const sl_ml_model_handle_t* handle,
                                      size_t index,
                                      TfLiteTensor** tensor);

/***************************************************************************//**
 * @brief
 *    Alias of @ref sl_ml_model_input_tensor.
 ******************************************************************************/
sl_status_t sl_ml_model_get_input(const sl_ml_model_handle_t* handle,
                                  size_t index,
                                  TfLiteTensor** tensor);

/***************************************************************************//**
 * @brief
 *    Alias of @ref sl_ml_model_output_tensor.
 ******************************************************************************/
sl_status_t sl_ml_model_get_output(const sl_ml_model_handle_t* handle,
                                   size_t index,
                                   TfLiteTensor** tensor);

/***************************************************************************//**
 * @brief
 *    Copy @p length bytes from @p buffer into input tensor @p index.
 *
 * @param[in] handle
 *    Pointer to a loaded model handle; must not be NULL.
 * @param[in] index
 *    Zero-based input tensor index.
 * @param[in] buffer
 *    Source bytes; must not be NULL.
 * @param[in] length
 *    Must equal the tensor byte size (`tensor->bytes`).
 *
 * @retval SL_STATUS_OK Bytes copied into the tensor.
 * @retval SL_STATUS_INVALID_PARAMETER Null handle/buffer or index out of range.
 * @retval SL_STATUS_NOT_INITIALIZED Model is not loaded.
 * @retval SL_STATUS_WOULD_OVERFLOW @p length does not equal `tensor->bytes`.
 ******************************************************************************/
sl_status_t sl_ml_model_set_input(sl_ml_model_handle_t* handle,
                                  size_t index,
                                  const void* buffer,
                                  size_t length);

/***************************************************************************//**
 * @brief
 *    Copy @p length bytes from output tensor @p index into @p buffer.
 *
 * @param[in] handle
 *    Pointer to a loaded model handle; must not be NULL.
 * @param[in] index
 *    Zero-based output tensor index.
 * @param[out] buffer
 *    Destination bytes; must not be NULL.
 * @param[in] length
 *    Must equal the tensor byte size (`tensor->bytes`).
 *
 * @retval SL_STATUS_OK Bytes copied into @p buffer.
 * @retval SL_STATUS_INVALID_PARAMETER Null handle/buffer or index out of range.
 * @retval SL_STATUS_NOT_INITIALIZED Model is not loaded.
 * @retval SL_STATUS_WOULD_OVERFLOW @p length does not equal `tensor->bytes`.
 ******************************************************************************/
sl_status_t sl_ml_model_copy_output(const sl_ml_model_handle_t* handle,
                                    size_t index,
                                    void* buffer,
                                    size_t length);

/***************************************************************************//**
 * @brief
 *    Write float class scores for output tensor @p out_idx into @p out.
 *
 * @details
 *    Dequantizes supported element types (`float32`, `int8`, `uint8`, `int16`).
 *    If values already look like probabilities (each in `[0, 1]` within a small
 *    epsilon and sum within `0.05` of `1.0`), copies them; otherwise applies a
 *    numerically stable Softmax. Does not mutate the arena-backed tensor.
 *
 * @param[in] handle
 *    Pointer to a loaded model handle; must not be NULL.
 * @param[in] out_idx
 *    Zero-based output tensor index.
 * @param[out] out
 *    Destination float scores; must not be NULL.
 * @param[in] out_count
 *    Must equal the number of elements in the output tensor.
 *
 * @retval SL_STATUS_OK Scores written to @p out.
 * @retval SL_STATUS_INVALID_PARAMETER Null handle/`out` or index out of range.
 * @retval SL_STATUS_NOT_INITIALIZED Model is not loaded.
 * @retval SL_STATUS_WOULD_OVERFLOW @p out_count does not match element count.
 * @retval SL_STATUS_INVALID_CONFIGURATION Unsupported tensor element type.
 ******************************************************************************/
sl_status_t sl_ml_model_get_probabilities(const sl_ml_model_handle_t* handle,
                                          size_t out_idx,
                                          float* out,
                                          size_t out_count);

/***************************************************************************//**
 * @brief
 *    Write the sum of handle buffer sizes to @p size (arena byte total).
 *
 * @details
 *    Reads handle metadata only; the interpreter need not be loaded. Does not
 *    return an arena pointer.
 *
 * @param[in] handle
 *    Pointer to a model handle; must not be NULL.
 * @param[out] size
 *    Receives the arena byte sum on success; must not be NULL.
 *
 * @retval SL_STATUS_OK Size written to @p size (may be zero).
 * @retval SL_STATUS_INVALID_PARAMETER @p handle or @p size is NULL, or
 *    @c buffer_sizes is NULL when @c buffer_count is positive.
 ******************************************************************************/
sl_status_t sl_ml_model_get_arena_size(const sl_ml_model_handle_t* handle, size_t* size);

/***************************************************************************//**
 * @}
 ******************************************************************************/
