/***************************************************************************//**
 * @file sl_ml_profiler_tflm_base.cc
 * @brief Profiler TFLM interpreter load helpers (`ml_profiler_tflm` implementation).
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

#include "sl_ml_profiler_tflm_base.h"
#include "sl_ml_silabs_profiler.h"

#include <climits>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <new>
#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)
#include <cstdlib>
#endif

#include "sl_ml_tflite_micro_model.h"
#include "sl_status.h"
#include "sl_tflite_micro_init.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include "tensorflow/lite/schema/schema_utils.h"
#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)
#include "sl_tflite_micro_all_opcode_resolver.h"
#endif

namespace {

/** Greedy planner peak; `true` (linear planner) roughly doubles arena vs inference-only. */
static constexpr bool k_profiler_preserve_all_tensors = false;

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

static uint8_t* g_v1_model_buffer_base = nullptr;
static uint8_t* g_v1_model_buffer = nullptr;
static int32_t g_v1_model_buffer_size = 0;
static sl_ml_model_handle_t* g_v1_loaded_handle = nullptr;

/***************************************************************************//**
 * @brief Free the dynamic-load heap tensor arena.
 ******************************************************************************/
static void free_v1_allocated_model_buffer(void)
{
  std::free(g_v1_model_buffer_base);
  g_v1_model_buffer_base = nullptr;
  g_v1_model_buffer = nullptr;
  g_v1_model_buffer_size = 0;
}

#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)

static constexpr int32_t k_v1_model_buffer_count = 1;
static int32_t g_v1_buffer_sizes[k_v1_model_buffer_count];
static uint8_t* g_v1_buffers[k_v1_model_buffer_count];
static int32_t g_v1_estimated_base_arena_size = 0;

static void reset_v1_dynamic_arena_state(void)
{
  free_v1_allocated_model_buffer();
  g_v1_estimated_base_arena_size = 0;
}

/***************************************************************************//**
 * @brief Base arena size for dynamic profiler load (`sl_tflite_micro_estimate_arena_size` or fallback).
 ******************************************************************************/
static int32_t profiler_series3_dynamic_base_arena_size(
  const uint8_t* flatbuffer,
  const tflite::MicroOpResolver& opcode_resolver,
  sl::ml::SilabsProfiler* profiler)
{
  if (g_v1_estimated_base_arena_size > 0) {
    return g_v1_estimated_base_arena_size;
  }

  const tflite::Model* const model = tflite::GetModel(flatbuffer);
  if (model != nullptr && model->version() == TFLITE_SCHEMA_VERSION) {
    size_t estimated_size = 0U;
    if (sl_tflite_micro_estimate_arena_size(
          model,
          opcode_resolver,
          &estimated_size,
          k_profiler_preserve_all_tensors,
          profiler) == SL_STATUS_OK
        && estimated_size > 0U
        && estimated_size <= static_cast<size_t>(INT32_MAX)) {
      g_v1_estimated_base_arena_size = static_cast<int32_t>(estimated_size);
      return g_v1_estimated_base_arena_size;
    }
  }

  g_v1_estimated_base_arena_size = SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE;
  return g_v1_estimated_base_arena_size;
}

/***************************************************************************//**
 * @brief Allocate the heap tensor arena and wire @p handle buffer metadata.
 ******************************************************************************/
static bool profiler_series3_bind_dynamic_arena(sl_ml_model_handle_t* handle, const uint8_t* flatbuffer)
{
  if (handle == nullptr || flatbuffer == nullptr || handle->opcode_resolver == nullptr) {
    return false;
  }

  if (g_v1_model_buffer_base == nullptr) {
    g_v1_model_buffer_size = profiler_series3_dynamic_base_arena_size(
      flatbuffer,
      *handle->opcode_resolver,
      &handle->profiler);
    g_v1_model_buffer_base = sli_ml_profiler_alloc_arena_buf(
      static_cast<size_t>(g_v1_model_buffer_size),
      &g_v1_model_buffer);
    if (g_v1_model_buffer_base == nullptr) {
      return false;
    }
  }

  g_v1_buffers[0] = g_v1_model_buffer;
  g_v1_buffer_sizes[0] = g_v1_model_buffer_size;
  handle->buffers = g_v1_buffers;
  handle->buffer_sizes = g_v1_buffer_sizes;
  handle->buffer_count = k_v1_model_buffer_count;
  if (handle->model_buffer_alignment <= 0) {
    handle->model_buffer_alignment = 4;
  }
  return true;
}

/***************************************************************************//**
 * @brief Opcode resolver for dynamic profiler loads.
 ******************************************************************************/
static tflite::MicroOpResolver& profiler_dynamic_opcode_resolver()
{
  SL_TFLITE_MICRO_OPCODE_RESOLVER(opcode_resolver);
  return opcode_resolver;
}

#else // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 0

static void reset_v1_dynamic_arena_state(void)
{
  free_v1_allocated_model_buffer();
}

#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

#else // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 0

#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)

static constexpr int32_t k_v1_model_buffer_count = 1;

#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

static uint8_t primary_tensor_arena_buffer_[SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE]
  __attribute__((section(".bss"))) __attribute__((aligned(4)));
static int32_t model_buffer_sizes_[1] = { SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE };
static uint8_t* model_buffers_[1] = { primary_tensor_arena_buffer_ };

#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)

/***************************************************************************//**
 * @brief Opcode resolver for dynamic profiler loads (static BSS arena path).
 ******************************************************************************/
static tflite::MicroOpResolver& profiler_dynamic_opcode_resolver()
{
  SL_TFLITE_MICRO_OPCODE_RESOLVER(opcode_resolver);
  return opcode_resolver;
}

#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION

} // namespace

/***************************************************************************//**
 * @brief Load a flatbuffer into @p handle with a profiler-wired TFLM interpreter.
 ******************************************************************************/
bool sl_ml_profiler_tflm_load(sl_ml_model_handle_t* handle, const void* flatbuffer)
{
  if (handle == nullptr || flatbuffer == nullptr || handle->opcode_resolver == nullptr
      || handle->buffers == nullptr || handle->buffer_sizes == nullptr || handle->buffer_count != 1
      || handle->buffers[0] == nullptr || handle->buffer_sizes[0] <= 0) {
    return false;
  }

  const tflite::Model* const model = tflite::GetModel(flatbuffer);
  if (model == nullptr || model->version() != TFLITE_SCHEMA_VERSION) {
    return false;
  }

  sl_ml_profiler_tflm_unload(handle);
  std::memset(handle->interpreter_storage, 0, sizeof(handle->interpreter_storage));

  uint8_t* const arena = handle->buffers[0];
  const size_t arena_size = static_cast<size_t>(handle->buffer_sizes[0]);

  auto* const interpreter = new (handle->interpreter_storage) SLMicroInterpreter(
    model,
    *handle->opcode_resolver,
    arena,
    arena_size,
    nullptr,
    &handle->profiler,
    k_profiler_preserve_all_tensors);

  handle->profiler.model_profiler = model;
  handle->profiler.interpreter_profiler = interpreter;
  handle->interpreter = interpreter;

  if (interpreter->AllocateTensors() != kTfLiteOk) {
    sl_ml_profiler_tflm_unload(handle);
    std::memset(handle->interpreter_storage, 0, sizeof(handle->interpreter_storage));
    return false;
  }

  handle->tflite_model = model;
  handle->arena = arena;
  handle->arena_size = arena_size;
  handle->arena_used_bytes = interpreter->arena_used_bytes();
  handle->inputs_count = interpreter->inputs_size();
  handle->outputs_count = interpreter->outputs_size();
  handle->state = SL_ML_MODEL_STATE_READY;
  return true;
}

/***************************************************************************//**
 * @brief Destroy the profiler interpreter in @p handle and clear profiler links.
 ******************************************************************************/
void sl_ml_profiler_tflm_unload(sl_ml_model_handle_t* handle)
{
  if (handle == nullptr || handle->interpreter == nullptr) {
    return;
  }

  reinterpret_cast<SLMicroInterpreter*>(handle->interpreter)->~SLMicroInterpreter();
  handle->interpreter = nullptr;
  handle->profiler.model_profiler = nullptr;
  handle->profiler.interpreter_profiler = nullptr;
}

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

/***************************************************************************//**
 * @brief Deinit the dynamic handle and free the heap tensor arena.
 ******************************************************************************/
void sli_ml_profiler_tflm_release_dynamic(void)
{
  if (g_v1_loaded_handle != nullptr) {
    sl_ml_model_deinit(g_v1_loaded_handle);
    g_v1_loaded_handle = nullptr;
  }
  reset_v1_dynamic_arena_state();
}

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION

#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)

/***************************************************************************//**
 * @brief Load the profiler debug flash model into @p handle.
 ******************************************************************************/
bool sl_ml_profiler_tflm_load_dynamic(sl_ml_model_handle_t& handle)
{
  const uint8_t* const flatbuffer_ptr = sli_ml_profiler_debug_model_buf();
  if (flatbuffer_ptr == nullptr) {
    return false;
  }

  if (handle.opcode_resolver == nullptr) {
    handle.opcode_resolver = &profiler_dynamic_opcode_resolver();
  }

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

  if (g_v1_loaded_handle != nullptr && g_v1_loaded_handle != &handle) {
    sl_ml_model_deinit(g_v1_loaded_handle);
  }
  reset_v1_dynamic_arena_state();

  if (!profiler_series3_bind_dynamic_arena(&handle, flatbuffer_ptr)) {
    return false;
  }
  if (!sl_ml_profiler_tflm_load(&handle, flatbuffer_ptr)) {
    handle.state = SL_ML_MODEL_STATE_UNINITIALIZED;
    reset_v1_dynamic_arena_state();
    return false;
  }
  g_v1_loaded_handle = &handle;
  (void)sli_ml_profiler_debug_model_bytes();
  return true;

#else // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 0

  handle.buffers = model_buffers_;
  handle.buffer_sizes = model_buffer_sizes_;
  handle.buffer_count = k_v1_model_buffer_count;
  if (!sl_ml_profiler_tflm_load(&handle, flatbuffer_ptr)) {
    return false;
  }
  (void)sli_ml_profiler_debug_model_bytes();
  return true;

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION
}

#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

/***************************************************************************//**
 * @brief Accelerator name for the current build.
 ******************************************************************************/
const char* sl_ml_profiler_get_accelerator_name(void)
{
#if (defined(MVP) || defined(MVP_NS) || defined(MVP_S))
  return "mvpv1";
#else
  return nullptr;
#endif
}

/***************************************************************************//**
 * @brief Resolve operator and builtin code from flatbuffer opcode.
 ******************************************************************************/
bool sli_ml_profiler_tflm_resolve_current_op(const tflite::Model* model,
                                            SLMicroInterpreter* interpreter,
                                            uint16_t operator_index,
                                            const tflite::Operator** op,
                                            tflite::BuiltinOperator* builtin_code)
{
  (void)interpreter;

  if (op == nullptr || builtin_code == nullptr || model == nullptr) {
    return false;
  }

  const tflite::SubGraph* subgraph = model->subgraphs()->Get(0);
  if (subgraph == nullptr || subgraph->operators() == nullptr) {
    return false;
  }

  const tflite::Operator* const resolved_op = subgraph->operators()->Get(operator_index);
  if (resolved_op == nullptr) {
    return false;
  }

  const auto& op_code = model->operator_codes()->Get(resolved_op->opcode_index());
  *op = resolved_op;
  *builtin_code =
    static_cast<tflite::BuiltinOperator>(tflite::GetBuiltinCode(op_code));
  return true;
}
