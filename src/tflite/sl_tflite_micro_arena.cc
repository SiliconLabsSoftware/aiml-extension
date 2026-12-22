/***************************************************************************//**
 * @file sl_tflite_micro_arena.cc
 * @brief Tensor arena allocation and size estimation for TensorFlow Lite Micro.
 *******************************************************************************
 * # License
 * <b>Copyright 2026 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * SPDX-License-Identifier: Zlib
 *
 ******************************************************************************/

#include "sl_tflite_micro_init.h"

#include <cstdlib>
#include <new>

#include "sl_status.h"
#include "sl_tflite_micro_debug_log.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_profiler_interface.h"

#ifndef SL_TFLITE_MICRO_ARENA_ESTIMATE_HAS_MEMORY_MANAGER
#define SL_TFLITE_MICRO_ARENA_ESTIMATE_HAS_MEMORY_MANAGER (0)
#endif
#if defined(__has_include)
#if __has_include("sl_memory_manager.h")
#include "sl_memory_manager.h"
#undef SL_TFLITE_MICRO_ARENA_ESTIMATE_HAS_MEMORY_MANAGER
#define SL_TFLITE_MICRO_ARENA_ESTIMATE_HAS_MEMORY_MANAGER (1)
#endif
#endif

namespace {

size_t estimate_arena_upper_limit_bytes(void)
{
#if SL_TFLITE_MICRO_ARENA_ESTIMATE_HAS_MEMORY_MANAGER
  return sl_memory_get_heap_region().size - (8U * 1024U);
#else
  return 512U * 1024U;
#endif
}

} // namespace

uint8_t* sl_tflite_micro_allocate_tensor_arena(size_t arena_size, uint8_t** tensor_arena)
{
  arena_size = ((arena_size + 16U - 1U) / 16U) * 16U;
  uint8_t* buffer_base = static_cast<uint8_t*>(std::malloc(arena_size + 8U));
  if (buffer_base == nullptr) {
    return nullptr;
  }
  *tensor_arena =
    reinterpret_cast<uint8_t*>((reinterpret_cast<uintptr_t>(buffer_base) + 16U - 1U) & ~(uintptr_t)(16U - 1U));
  return buffer_base;
}

sl_status_t sl_tflite_micro_estimate_arena_size(const tflite::Model* model,
                                                const tflite::MicroOpResolver& opcode_resolver,
                                                size_t* estimated_size,
                                                bool preserve_all_tensors,
                                                tflite::MicroProfilerInterface* profiler)
{
  if (model == nullptr || estimated_size == nullptr) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  size_t upper_limit = estimate_arena_upper_limit_bytes();
  size_t lower_limit = 2048U;

  int last_working_buffer_size = -1;
  size_t last_working_arena_used_bytes = 0U;
  const bool current_debug_log_status = sl_tflite_micro_is_debug_log_enabled();
  alignas(alignof(tflite::MicroInterpreter)) uint8_t
    dummy_interpreter_buffer[sizeof(tflite::MicroInterpreter)];

  sl_tflite_micro_enable_debug_log(false);

  while (upper_limit > lower_limit) {
    void* buffer = std::malloc(upper_limit);
    if (buffer == nullptr) {
      upper_limit -= 1024U;
    } else {
      std::free(buffer);
      break;
    }
  }

  while ((upper_limit > lower_limit) && ((upper_limit - lower_limit) > 128U)) {
    const size_t buffer_size = (upper_limit + lower_limit) / 2U;

    uint8_t* buffer = nullptr;
    uint8_t* buffer_base = sl_tflite_micro_allocate_tensor_arena(buffer_size, &buffer);

    if (buffer_base == nullptr) {
      upper_limit = buffer_size;
      continue;
    }

    tflite::MicroInterpreter* dummy_interpreter = new (dummy_interpreter_buffer) tflite::MicroInterpreter(
      model,
      opcode_resolver,
      buffer,
      buffer_size,
      nullptr,
      profiler,
      preserve_all_tensors);
    if (dummy_interpreter->AllocateTensors() != kTfLiteOk) {
      lower_limit = buffer_size + 1U;
    } else {
      last_working_buffer_size = static_cast<int>(buffer_size);
      last_working_arena_used_bytes = dummy_interpreter->arena_used_bytes();
      upper_limit = buffer_size;
    }
    dummy_interpreter->~MicroInterpreter();

    std::free(buffer_base);
  }

  sl_tflite_micro_enable_debug_log(current_debug_log_status);

  if (last_working_buffer_size < 0) {
    *estimated_size = 0U;
    return SL_STATUS_ALLOCATION_FAILED;
  }

  // Heap allocation: prefer reported arena usage over the probe buffer capacity.
  size_t estimated = last_working_arena_used_bytes;
  if (estimated == 0U) {
    estimated = static_cast<size_t>(last_working_buffer_size);
  }
  estimated += 256U;
  if (estimated < static_cast<size_t>(last_working_buffer_size)) {
    estimated = static_cast<size_t>(last_working_buffer_size);
  }
  *estimated_size = estimated;
  return SL_STATUS_OK;
}
