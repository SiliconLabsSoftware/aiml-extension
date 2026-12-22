/***************************************************************************//**
 * @file
 *   sl_ml_profiler_tflm.cc
 * @brief
 *   Shared profiler dynamic model load helpers for the active TFLM integration.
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

#include "sl_ml_profiler_tflm.h"
#include "sl_ml_profiler_platform.h"
#include <cinttypes>
#include <cstdio>
#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)
#include <cstdlib>
#endif
#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)
#if defined(__has_include)
#if __has_include("tensorflow/lite/schema/schema_generated.h")
#include "tensorflow/lite/schema/schema_generated.h"
#elif __has_include("schema_generated.h")
#include "schema_generated.h"
#endif
#if __has_include("flatbuffers/verifier.h")
#include "flatbuffers/verifier.h"
#endif
#endif
#endif

#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)

/***************************************************************************//**
 * @brief Return whether the flatbuffer at @p ptr has a TFL3 identifier at offset 4.
 ******************************************************************************/
bool sli_ml_profiler_is_tfl3(const uint8_t* ptr)
{
  return ptr[4] == 'T' && ptr[5] == 'F' && ptr[6] == 'L' && ptr[7] == '3';
}

/***************************************************************************//**
 * @brief Flash address of the appended model (fixed config or end of linked image when -1).
 ******************************************************************************/
static uintptr_t profiler_model_base_addr()
{
  const intptr_t configured = static_cast<intptr_t>(SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR);
  if (configured == -1) {
    const uintptr_t image_end = sl::ml::sl_ml_profiler_code_flash_end();
    return (image_end + 3u) & ~static_cast<uintptr_t>(3u);
  }
  return static_cast<uintptr_t>(SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR);
}

static bool     g_profiler_debug_model_bytes_cached = false;
static uint32_t g_profiler_debug_model_bytes        = 0;

/***************************************************************************//**
 * @brief Return the profiler debug model flatbuffer, or `nullptr` if the header is invalid.
 ******************************************************************************/
static const uint8_t* profiler_debug_model_buf_probe(bool log_on_invalid)
{
  const uint8_t* const flatbuffer_ptr =
    reinterpret_cast<const uint8_t*>(profiler_model_base_addr());
  if (!sli_ml_profiler_is_tfl3(flatbuffer_ptr)) {
    if (log_on_invalid) {
      std::printf(
        "[ml] Invalid TFLite flatbuffer header at 0x%08lX (missing TFL3)\n",
        (unsigned long)flatbuffer_ptr);
    }
    return nullptr;
  }
  return flatbuffer_ptr;
}

const uint8_t* sli_ml_profiler_debug_model_buf()
{
  return profiler_debug_model_buf_probe(true);
}

/***************************************************************************//**
 * @brief Return the full appended `.tflite` size (weights included), or 0.
 *
 * @details
 *   `tflite::Model::Verify` takes `flatbuffers::Verifier&` (not `SizeVerifier`).
 *   Binary-search the smallest bound that still verifies; the verifier only
 *   reads offsets the model already references.
 ******************************************************************************/
static uint32_t tflite_model_byte_size(const uint8_t* buf)
{
  constexpr uint32_t k_max_model_bytes = 8u * 1024u * 1024u;
  uint32_t lo                          = 8u;
  uint32_t hi                          = k_max_model_bytes;
  uint32_t result                      = 0u;

  while (lo <= hi) {
    const uint32_t mid = lo + ((hi - lo) / 2u);
    ::flatbuffers::Verifier verifier(buf, mid);
    if (tflite::VerifyModelBuffer(verifier)) {
      result = mid;
      if (mid == 0u) {
        break;
      }
      hi = mid - 1u;
    } else {
      lo = mid + 1u;
    }
  }
  return result;
}

static void profiler_debug_model_cache_byte_size(uint32_t byte_size)
{
  g_profiler_debug_model_bytes        = byte_size;
  g_profiler_debug_model_bytes_cached = (byte_size != 0u);
}

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

/***************************************************************************//**
 * @brief Retry dynamic model load while doubling primary-buffer headroom between attempts.
 ******************************************************************************/
bool sli_ml_profiler_load_headroom_retry(sli_ml_profiler_load_attempt_fn attempt_fn,
                                        void* context)
{
  auto* const retry_state = static_cast<sli_ml_profiler_load_retry_ctx*>(context);
  retry_state->abort_retries = false;
  int32_t headroom = SL_ML_PROFILER_MODEL_BUFFER_HEADROOM_SIZE;
  const int32_t max_retries = SL_ML_PROFILER_MAX_MODEL_BUFFER_HEADROOM_RETRIES;
  for (int32_t attempt = 0; attempt <= max_retries; ++attempt) {
    if (attempt_fn(context, headroom)) {
      return true;
    }
    if (retry_state->abort_retries) {
      return false;
    }
    headroom *= 2;
    if (attempt < max_retries) {
      std::printf(
        "[ml] Retrying model load with %" PRId32 " bytes of buffer headroom\n",
        headroom);
    }
  }
  return false;
}

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION
#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

/***************************************************************************//**
 * @brief Return serialized byte length of the profiler debug flatbuffer, or 0.
 ******************************************************************************/
uint32_t sli_ml_profiler_debug_model_bytes()
{
#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1)
  if (g_profiler_debug_model_bytes_cached) {
    return g_profiler_debug_model_bytes;
  }
  const uint8_t* const buf = profiler_debug_model_buf_probe(false);
  if (buf == nullptr) {
    return 0;
  }
  const uint32_t byte_size = tflite_model_byte_size(buf);
  profiler_debug_model_cache_byte_size(byte_size);
  return byte_size;
#else
  return 0;
#endif
}

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

/***************************************************************************//**
 * @brief Allocate a heap tensor arena and return an alignment-adjusted pointer into it.
 ******************************************************************************/
uint8_t* sli_ml_profiler_alloc_arena_buf(size_t arena_size, uint8_t** aligned_buffer)
{
  arena_size = (arena_size + SL_ML_PROFILER_MODEL_BUFFER_ALIGNMENT - 1u)
               & ~(SL_ML_PROFILER_MODEL_BUFFER_ALIGNMENT - 1u);
  uint8_t* buffer_base = static_cast<uint8_t*>(
    std::malloc(arena_size + SL_ML_PROFILER_MODEL_BUFFER_ALIGNMENT));
  if (buffer_base == nullptr) {
    return nullptr;
  }
  *aligned_buffer = reinterpret_cast<uint8_t*>(
    (reinterpret_cast<uintptr_t>(buffer_base) + SL_ML_PROFILER_MODEL_BUFFER_ALIGNMENT - 1u)
    & ~(SL_ML_PROFILER_MODEL_BUFFER_ALIGNMENT - 1u));
  return buffer_base;
}

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION
