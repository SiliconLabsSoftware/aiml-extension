/***************************************************************************/ /**
 * @file sl_ml_profiler_tflm.h
 * @brief Shared TFLM profiler load helpers and dynamic model utilities.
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
#ifndef SL_ML_PROFILER_TFLM_H
#define SL_ML_PROFILER_TFLM_H

// Profiler configuration
#include "sl_ml_profiler_config.h"

#ifndef CUSTOM_OP_RESOLVER_EN
#define CUSTOM_OP_RESOLVER_EN (0)
#endif

#ifndef SL_ML_PROFILER_MAX_MODEL_BUFFERS
#define SL_ML_PROFILER_MAX_MODEL_BUFFERS (8)
#endif

#ifndef SL_ML_PROFILER_MODEL_BUFFER_ALIGNMENT
#define SL_ML_PROFILER_MODEL_BUFFER_ALIGNMENT (16)
#endif

#ifndef SL_ML_PROFILER_MAX_MODEL_BUFFER_HEADROOM_RETRIES
#define SL_ML_PROFILER_MAX_MODEL_BUFFER_HEADROOM_RETRIES (4)
#endif

namespace sl {
namespace ml {
class SilabsProfiler;
} // namespace ml
} // namespace sl

/***************************************************************************//**
 * @defgroup ml_profiler_tflm TFLM integration
 * @ingroup ml_profiler
 * @brief Application hooks for the profiler TFLM backend selected at build time.
 *
 * @details
 * SLC resolves the virtual @c ml_profiler_tflm component to one target-specific implementation.
 * Application code does not select the backend at runtime.
 *
 * Application code normally calls only:
 * - @ref sl_ml_profiler_get_accelerator_name()
 * - @ref sl_ml_profiler_tflm_load_dynamic() when @c SL_ML_ENABLE_DYNAMIC_MODEL_LOAD is @c 1
 *
 * @{
 ******************************************************************************/

#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

/***************************************************************************//**
 * @brief Registered TFLM hardware accelerator for this firmware build.
 * @ingroup ml_profiler_tflm
 *
 * @return Non-empty name (for example `mvpv1` on MVP builds), or `nullptr` when
 *         no accelerator is registered for the selected TFLM backend.
 ******************************************************************************/
const char* sl_ml_profiler_get_accelerator_name(void);

#ifdef __cplusplus
}
#endif

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */

#if (SL_ML_ENABLE_DYNAMIC_MODEL_LOAD == 1) || defined(DOXYGEN)

/***************************************************************************//**
 * @brief
 *    Return whether @p ptr begins with a TFL3 flatbuffer identifier at offset 4.
 *
 * @param[in] ptr
 *    Pointer to the start of a candidate flatbuffer in memory.
 *
 * @return
 *    `true` when bytes at offset 4 are `TFL3`.
 ******************************************************************************/
bool sli_ml_profiler_is_tfl3(const uint8_t* ptr);

/***************************************************************************//**
 * @brief
 *    Return the profiler debug model flatbuffer when the TFL3 header is valid.
 *
 * @details
 *    Reads from `SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR`, or from
 *    `sl_ml_profiler_code_flash_end()` (4-byte aligned) when that macro is
 *    -1. Logs and returns `nullptr`
 *    when the identifier check fails.
 *
 * @return
 *    CPU pointer to the model flatbuffer, or `nullptr` on header error.
 ******************************************************************************/
const uint8_t* sli_ml_profiler_debug_model_buf();

#endif // SL_ML_ENABLE_DYNAMIC_MODEL_LOAD

/***************************************************************************//**
 * @brief
 *    Return the serialized byte length of the profiler debug flatbuffer.
 *
 * @details
 *    When `SL_ML_ENABLE_DYNAMIC_MODEL_LOAD` is 1, reads the same TFL3 model as
 *    @ref sli_ml_profiler_debug_model_buf and returns the smallest length that
 *    still passes `tflite::VerifyModelBuffer` (full `.tflite`, including
 *    weights). Returns 0 when dynamic load is off, the header is invalid, or
 *    verification fails.
 *
 * @return
 *    Model size in bytes, or 0.
 ******************************************************************************/
uint32_t sli_ml_profiler_debug_model_bytes();

#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)

#include <cstddef>
#include <cstdint>

/***************************************************************************//**
 * @brief
 *    Release heap tensor arenas used for dynamic profiler model loads.
 ******************************************************************************/
void sli_ml_profiler_tflm_release_dynamic(void);

/***************************************************************************//**
 * @brief
 *    Allocate a heap block and return an alignment-adjusted pointer into it.
 *
 * @param[in] arena_size
 *    Requested usable size in bytes (rounded up to `SL_ML_PROFILER_MODEL_BUFFER_ALIGNMENT`).
 * @param[out] aligned_buffer
 *    Receives the aligned pointer inside the allocation.
 *
 * @return
 *    Base pointer passed to `free`, or `nullptr` on allocation failure.
 ******************************************************************************/
uint8_t* sli_ml_profiler_alloc_arena_buf(size_t arena_size, uint8_t** aligned_buffer);

/***************************************************************************//**
 * @brief
 *    Callback for one dynamic model load attempt with a given region-0 headroom.
 *
 * @param[in] context
 *    Load-specific state; must begin with @ref sli_ml_profiler_load_retry_ctx.
 * @param[in] headroom
 *    Extra bytes added to the primary model buffer for this attempt.
 *
 * @return
 *    `true` when the load succeeds.
 ******************************************************************************/
typedef bool (*sli_ml_profiler_load_attempt_fn)(void* context, int32_t headroom);

/***************************************************************************//**
 * @brief
 *    Shared state for @ref sli_ml_profiler_load_headroom_retry attempt callbacks.
 ******************************************************************************/
struct sli_ml_profiler_load_retry_ctx {
  /** Set to `true` by the attempt callback to stop headroom retries (for example on malloc failure). */
  bool abort_retries;
};

/***************************************************************************//**
 * @brief
 *    Retry a dynamic model load while doubling primary-buffer headroom between attempts.
 *
 * @param[in] attempt_fn
 *    Called with @p context and the headroom added to region 0.
 * @param[in,out] context
 *    State for @p attempt_fn; must begin with @ref sli_ml_profiler_load_retry_ctx.
 *
 * @return
 *    `true` when @p attempt_fn succeeds.
 ******************************************************************************/
bool sli_ml_profiler_load_headroom_retry(sli_ml_profiler_load_attempt_fn attempt_fn,
                                        void* context);

#endif // SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION

/** @endcond */

/** @} */

#endif // SL_ML_PROFILER_TFLM_H
