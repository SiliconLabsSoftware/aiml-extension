/***************************************************************************//**
 * @file
 *   sl_ml_profiler_tflm_ntk.cc
 * @brief
 *   Profiler TFLM interpreter load helpers (`SLTfliteMicroModel` integration).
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

#include "sl_ml_profiler_tflm_ntk.h"
#include "sl_ml_silabs_profiler.h"

#include <cinttypes>
#include <cstdio>
#include <climits>
#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)
#include <cstdlib>
#endif

#include "compiled_model/tflite_micro_accelerator.hpp"
#include "compiled_model/tflite_micro_compiled_allocator.hpp"
#include "micro_allocator.h"
#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)
#if (CUSTOM_OP_RESOLVER_EN)
#include "sl_tflite_micro_all_opcode_resolver.h"
#else
#include "all_ops_resolver.h"
#endif
#endif

/***************************************************************************//**
 * @brief Build a profiler-wired `SLMicroInterpreter` in the model interpreter buffer.
 ******************************************************************************/
tflite::MicroInterpreter* SLTfliteMicroModel::create_interpreter()
{
  auto* interpreter = new (_interpreter_buffer) SLMicroInterpreter(
    flatbuffer_model(),
    *ops_resolver(),
    allocator(),
    nullptr,
    _custom_profiler);

  _custom_profiler->model_profiler = flatbuffer_model();
  _custom_profiler->interpreter_profiler = interpreter;

  return interpreter;
}

#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

static uint8_t* g_model_buffer_bases[SL_ML_PROFILER_MAX_MODEL_BUFFERS] = {};
static uint8_t* g_model_buffers[SL_ML_PROFILER_MAX_MODEL_BUFFERS] = {};
static int32_t g_model_buffer_sizes[SL_ML_PROFILER_MAX_MODEL_BUFFERS] = {};
static int32_t g_model_buffer_count = 0;
static SLTfliteMicroModel* g_loaded_dynamic_model = nullptr;

/***************************************************************************//**
 * @brief Region count from a compiled memory plan (1 when @p memory_plan is `nullptr`).
 ******************************************************************************/
static int32_t model_buffer_count_from_flatbuffer(const npu_toolkit::CompiledMemoryPlan* memory_plan)
{
  if (memory_plan == nullptr) {
    return 1;
  }

  return static_cast<int32_t>(memory_plan->n_memory_regions());
}

/***************************************************************************//**
 * @brief Fill per-region buffer sizes from a compiled memory plan.
 ******************************************************************************/
static bool model_buffer_sizes_from_flatbuffer(const npu_toolkit::CompiledMemoryPlan* memory_plan,
                                               int32_t buffer_count,
                                               int32_t* buffer_sizes)
{
  if (buffer_count <= 0 || buffer_sizes == nullptr) {
    return false;
  }

  if (memory_plan == nullptr) {
    buffer_sizes[0] = SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE;
    return buffer_sizes[0] > 0;
  }

  for (int32_t i = 0; i < buffer_count; ++i) {
    const uint32_t region_size = memory_plan->memory_region_size(i);
    if (region_size == 0u || region_size > static_cast<uint32_t>(INT32_MAX)) {
      std::printf(
        "[ml] Invalid memory region %" PRId32 " size %" PRIu32 "\n",
        static_cast<int32_t>(i),
        region_size);
      return false;
    }
    buffer_sizes[i] = static_cast<int32_t>(region_size);
  }

  return true;
}

/***************************************************************************//**
 * @brief Free all heap model buffers owned by this module.
 ******************************************************************************/
static void free_allocated_model_buffers(void)
{
  for (int32_t i = 0; i < g_model_buffer_count; ++i) {
    std::free(g_model_buffer_bases[i]);
    g_model_buffer_bases[i] = nullptr;
    g_model_buffers[i] = nullptr;
    g_model_buffer_sizes[i] = 0;
  }
  g_model_buffer_count = 0;
}

/***************************************************************************//**
 * @brief Clear the dynamic model reference and free heap model buffers.
 ******************************************************************************/
void sli_ml_profiler_tflm_release_dynamic(void)
{
  g_loaded_dynamic_model = nullptr;
  free_allocated_model_buffers();
}

#else // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 0

static uint8_t primary_tensor_arena_buffer_[SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE]
  __attribute__((section(".bss"))) __attribute__((aligned(4)));
static uint8_t weights_paging_buffer_[SL_ML_PROFILER_MODEL_PAGING_BUFFER_SIZE]
  __attribute__((section(".bss"))) __attribute__((aligned(4)));
const int32_t model_buffer_sizes_[2] = {
  SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE,
  SL_ML_PROFILER_MODEL_PAGING_BUFFER_SIZE
};
uint8_t* model_buffers_[2] = {
  primary_tensor_arena_buffer_,
  weights_paging_buffer_
};

static constexpr int32_t k_profiler_model_buffer_count =
  sizeof(model_buffer_sizes_) / sizeof(model_buffer_sizes_[0]);

/***************************************************************************//**
 * @brief Region count for the model at @p flatbuffer_ptr.
 ******************************************************************************/
static int32_t model_buffer_count_from_flatbuffer(const void* flatbuffer_ptr)
{
  const npu_toolkit::CompiledMemoryPlan* memory_plan =
    npu_toolkit::TfliteMicroCompiledAllocator::retrieve_memory_plan(flatbuffer_ptr);

  if (memory_plan == nullptr) {
    return 1;
  }

  return memory_plan->n_memory_regions();
}

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION

#if (CUSTOM_OP_RESOLVER_EN)
/***************************************************************************//**
 * @brief Opcode resolver for dynamic profiler model loads.
 ******************************************************************************/
static tflite::MicroOpResolver& sl_tflite_micro_opcode_resolver()
{
  SL_TFLITE_MICRO_OPCODE_RESOLVER(opcode_resolver);
  return opcode_resolver;
}
#endif

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

struct sli_ml_profiler_micro_model_load_retry_context : sli_ml_profiler_load_retry_ctx {
  SLTfliteMicroModel* model;
  const uint8_t* flatbuffer_ptr;
  tflite::MicroOpResolver* opcode_resolver;
  int32_t model_buffer_count;
  int32_t planned_buffer_sizes[SL_ML_PROFILER_MAX_MODEL_BUFFERS];
};

/***************************************************************************//**
 * @brief One headroom retry attempt for dynamic load into an `SLTfliteMicroModel`.
 ******************************************************************************/
static bool sli_ml_profiler_tflm_load_headroom_try(void* context, int32_t headroom)
{
  auto* const ctx = static_cast<sli_ml_profiler_micro_model_load_retry_context*>(context);
  const int32_t model_buffer_count = ctx->model_buffer_count;

  g_model_buffer_count = model_buffer_count;
  for (int32_t i = 0; i < model_buffer_count; ++i) {
    g_model_buffer_sizes[i] = ctx->planned_buffer_sizes[i] + ((i == 0) ? headroom : 0);
    g_model_buffer_bases[i] = sli_ml_profiler_alloc_arena_buf(
      static_cast<size_t>(g_model_buffer_sizes[i]),
      &g_model_buffers[i]);
    if (g_model_buffer_bases[i] == nullptr) {
      std::printf(
        "[ml] Failed to allocate %" PRId32 " bytes for model buffer %" PRId32 "\n",
        static_cast<int32_t>(g_model_buffer_sizes[i]),
        static_cast<int32_t>(i));
      free_allocated_model_buffers();
      ctx->abort_retries = true;
      return false;
    }
    std::printf(
      "[ml] Allocated model buffer %" PRId32 ": %" PRId32 " bytes\n",
      static_cast<int32_t>(i),
      static_cast<int32_t>(g_model_buffer_sizes[i]));
  }

  ::npu_toolkit::register_tflite_micro_accelerator();

  if (ctx->model->load(
        ctx->flatbuffer_ptr,
        ctx->opcode_resolver,
        g_model_buffers,
        g_model_buffer_sizes,
        model_buffer_count)) {
    g_loaded_dynamic_model = ctx->model;
    return true;
  }

  free_allocated_model_buffers();
  return false;
}

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION

/***************************************************************************//**
 * @brief Load the profiler debug flash model into @p model.
 ******************************************************************************/
bool sl_ml_profiler_tflm_load_dynamic(SLTfliteMicroModel& model)
{
#if (CUSTOM_OP_RESOLVER_EN)
  tflite::MicroOpResolver& opcode_resolver = sl_tflite_micro_opcode_resolver();
#else
  static tflite::AllOpsResolver opcode_resolver;
#endif

  const uint8_t* const flatbuffer_ptr = sli_ml_profiler_debug_model_buf();
  if (flatbuffer_ptr == nullptr) {
    return false;
  }

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

  const npu_toolkit::CompiledMemoryPlan* memory_plan =
    npu_toolkit::TfliteMicroCompiledAllocator::retrieve_memory_plan(flatbuffer_ptr);
  const int32_t model_buffer_count = model_buffer_count_from_flatbuffer(memory_plan);

  if (model_buffer_count <= 0 || model_buffer_count > SL_ML_PROFILER_MAX_MODEL_BUFFERS) {
    std::printf(
      "[ml] Model requires %" PRId32 " buffers but profiler firmware supports %" PRId32 "\n",
      static_cast<int32_t>(model_buffer_count),
      static_cast<int32_t>(SL_ML_PROFILER_MAX_MODEL_BUFFERS));
    return false;
  }

  if (g_loaded_dynamic_model != nullptr) {
    g_loaded_dynamic_model->unload();
    g_loaded_dynamic_model = nullptr;
  }
  free_allocated_model_buffers();

  sli_ml_profiler_micro_model_load_retry_context retry_context = {};
  retry_context.model = &model;
  retry_context.flatbuffer_ptr = flatbuffer_ptr;
  retry_context.opcode_resolver = &opcode_resolver;
  retry_context.model_buffer_count = model_buffer_count;
  if (!model_buffer_sizes_from_flatbuffer(
        memory_plan,
        model_buffer_count,
        retry_context.planned_buffer_sizes)) {
    return false;
  }

  if (!sli_ml_profiler_load_headroom_retry(
        sli_ml_profiler_tflm_load_headroom_try,
        &retry_context)) {
    return false;
  }
  (void)sli_ml_profiler_debug_model_bytes();
  return true;

#else // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 0

  const int32_t model_buffer_count = model_buffer_count_from_flatbuffer(flatbuffer_ptr);

  if (model_buffer_count <= 0 || model_buffer_count > k_profiler_model_buffer_count) {
    std::printf(
      "[ml] Model requires %" PRId32 " buffers but profiler firmware provides %" PRId32 "\n",
      static_cast<int32_t>(model_buffer_count),
      static_cast<int32_t>(k_profiler_model_buffer_count));
    return false;
  }

  ::npu_toolkit::register_tflite_micro_accelerator();

  if (!model.load(
        flatbuffer_ptr,
        &opcode_resolver,
        model_buffers_,
        model_buffer_sizes_,
        model_buffer_count)) {
    return false;
  }
  (void)sli_ml_profiler_debug_model_bytes();
  return true;

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION
}

/***************************************************************************//**
 * @brief Deprecated alias for @ref sl_ml_profiler_tflm_load_dynamic (EdgeML SDK 3.1.0).
 ******************************************************************************/
bool load_dynamic_tflite_micro_model(SLTfliteMicroModel& model)
{
  return sl_ml_profiler_tflm_load_dynamic(model);
}

#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1) && (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD != 1)

/***************************************************************************//**
 * @brief No-op `sli_ml_profiler_tflm_release_dynamic` when dynamic model load is disabled.
 ******************************************************************************/
void sli_ml_profiler_tflm_release_dynamic(void)
{
}

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION && !SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

/***************************************************************************//**
 * @brief Registered TFLM hardware accelerator name, if any.
 ******************************************************************************/
const char* sl_ml_profiler_get_accelerator_name(void)
{
  auto* accelerator = npu_toolkit::get_tflite_micro_accelerator();
  if (accelerator == nullptr) {
    return nullptr;
  }

  const char* name = accelerator->name();
  if (name == nullptr || name[0] == '\0') {
    return nullptr;
  }

  return name;
}

/***************************************************************************//**
 * @brief Resolve operator and builtin code from node registration (current subgraph).
 ******************************************************************************/
bool sli_ml_profiler_tflm_resolve_current_op(const tflite::Model* model,
                                            SLMicroInterpreter* interpreter,
                                            uint16_t operator_index,
                                            const tflite::Operator** op,
                                            tflite::BuiltinOperator* builtin_code)
{
  if (op == nullptr || builtin_code == nullptr || model == nullptr || interpreter == nullptr) {
    return false;
  }

  const int subgraph_index = interpreter->graph_.GetCurrentSubgraphIndex();
  const auto* subgraph = model->subgraphs()->Get(subgraph_index);
  if (subgraph == nullptr || subgraph->operators() == nullptr) {
    return false;
  }

  const tflite::SubgraphAllocations* allocations = interpreter->graph_.GetAllocations();
  const tflite::NodeAndRegistration* node_and_regs = nullptr;
  if (allocations != nullptr && subgraph_index >= 0) {
    node_and_regs = allocations[subgraph_index].node_and_registrations;
  }
  if (node_and_regs == nullptr) {
    return false;
  }

  const tflite::NodeAndRegistration* node_and_registration = &node_and_regs[operator_index];
  const tflite::Operator* const resolved_op = subgraph->operators()->Get(operator_index);
  if (resolved_op == nullptr || node_and_registration->registration == nullptr) {
    return false;
  }

  *op = resolved_op;
  *builtin_code = static_cast<tflite::BuiltinOperator>(
    node_and_registration->registration->builtin_code);
  return true;
}
