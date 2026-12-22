/***************************************************************************//**
 * @file sl_ml_profiler_config.h
 * @brief Model profiler configuration (`ml_profiler` component template); option semantics are on @ref ml_profiler_config.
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

/***************************************************************************//**
 * @defgroup ml_profiler_config Profiler configuration
 * @ingroup ml_profiler
 * @brief Instance options from the @c ml_profiler component configuration template.
 *
 * @details Simplicity Studio copies this template into the project as @c sl_ml_profiler_config.h.
 * Use the Configuration Wizard on that file, or edit the macros directly.
 *
 * ## How options relate
 *
 * - **Session length:** @c SL_NUMBER_OF_SAMPLES_TO_PROCESS stands alone; it ends the profiling session after
 *   that many @c Invoke() calls.
 * - **Dynamic model load:** When @c SL_ML_ENABLE_DYNAMIC_MODEL_LOAD is @c 1, firmware loads a TFL3 model from
 *   flash using @c SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR (@c -1 means the first free address after the linked
 *   application image). When @c 0, the application supplies the model as usual for the TFLM integration.
 * - **Tensor memory:** @c SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION selects heap buffers sized from the compiled
 *   memory plan (@c 1, template default) versus static BSS arenas (@c 0). With @c 0, sizes come from
 *   @c SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE and @c SL_ML_PROFILER_MODEL_PAGING_BUFFER_SIZE. With @c 1,
 *   @c SL_ML_PROFILER_MODEL_BUFFER_HEADROOM_SIZE is added on each failed load retry (doubled between attempts);
 *   primary and paging sizes are still used if the memory plan is missing.
 * - **Output:** @c SL_ML_ENABLE_PROFILER_DEBUG_MSG selects DCH output (@c 1) versus VCOM text (@c 0). It does
 *   not change model load or tensor sizing.
 *
 * | Macro | Description | Default |
 * |-------|-------------|---------|
 * | @c SL_NUMBER_OF_SAMPLES_TO_PROCESS | @c Invoke() count per profiling session | @c 1 |
 * | @c SL_ML_ENABLE_DYNAMIC_MODEL_LOAD | Load TFL3 model from flash (uses @c SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR) | @c 0 |
 * | @c SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION | Heap buffers from memory plan; @c 0 uses BSS arena macros below | @c 1 (template) |
 * | @c SL_ML_ENABLE_PROFILER_DEBUG_MSG | DCH output (@c 1) or VCOM iostream (@c 0) | @c 0 |
 * | @c SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE | Primary arena when BSS path or heap fallback | @c 147456 (144 KiB) |
 * | @c SL_ML_PROFILER_MODEL_PAGING_BUFFER_SIZE | Paging buffer when BSS path | @c 32768 (32 KiB) |
 * | @c SL_ML_PROFILER_MODEL_BUFFER_HEADROOM_SIZE | Per-retry headroom when heap path is on | @c 4096 |
 * | @c SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR | Flash base when dynamic load is on; @c -1 after app image | @c -1 |
 */

 // <<< Use Configuration Wizard in Context Menu >>>

#ifndef SL_ML_PROFILER_CONFIG_H
#define SL_ML_PROFILER_CONFIG_H

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */

/*******************************************************************************
 ******************************   DEFINES   ************************************
 ******************************************************************************/

// <o SL_NUMBER_OF_SAMPLES_TO_PROCESS> Number of frames/samples to process
// <i> Ends the session after this many Invoke() calls. Independent of load, buffer, and output options.
// <i> Default: 1
#define SL_NUMBER_OF_SAMPLES_TO_PROCESS                     (1)

// <e SL_ML_ENABLE_DYNAMIC_MODEL_LOAD> Load TFL3 model from flash at load time
// <i> When 1, firmware loads from SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR (see below).
// <i> When 0, the application must provide the model. Requires TFL3 when enabled.
// <i> Default: 0
#define SL_ML_ENABLE_DYNAMIC_MODEL_LOAD                           (0)
// </e>

// <e SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION> Heap tensor buffers from compiled memory plan
// <i> When 1, buffers are malloc'd using the memory plan; SL_ML_PROFILER_MODEL_BUFFER_HEADROOM_SIZE
// <i> applies on failed loads. When 0, use SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE and
// <i> SL_ML_PROFILER_MODEL_PAGING_BUFFER_SIZE in BSS. Primary size is also a heap fallback.
// <i> Default: 1
#define SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION                    (1)
// </e>

// <e SL_ML_ENABLE_PROFILER_DEBUG_MSG> Profiler output on debug channel (DCH)
// <i> When 1, session data uses DCH. When 0, text goes to the default VCOM iostream.
// <i> Does not affect SL_ML_ENABLE_DYNAMIC_MODEL_LOAD or buffer allocation.
// <i> Default: 0
#define SL_ML_ENABLE_PROFILER_DEBUG_MSG                           (0)
// </e>

// <o SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE> Primary tensor arena size (bytes)
// <i> Used when SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION is 0, and as heap fallback when the
// <i> compiled memory plan is missing. Pair with SL_ML_PROFILER_MODEL_PAGING_BUFFER_SIZE on BSS path.
// <i> Default: 147456
#define SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE                         (147456)

// <o SL_ML_PROFILER_MODEL_PAGING_BUFFER_SIZE> Model paging buffer size (bytes)
// <i> Used when SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION is 0 together with
// <i> SL_ML_PROFILER_PRIMARY_TENSOR_ARENA_SIZE.
// <i> Default: 32768
#define SL_ML_PROFILER_MODEL_PAGING_BUFFER_SIZE                                  (32768)

// <o SL_ML_PROFILER_MODEL_BUFFER_HEADROOM_SIZE> Heap load retry headroom (bytes)
// <i> Only when SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION is 1. Added to region 0 each retry;
// <i> doubled between attempts until load succeeds or retries are exhausted.
// <i> Default: 4096
#define SL_ML_PROFILER_MODEL_BUFFER_HEADROOM_SIZE                (4096)

// <o SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR> Flash address for dynamic model load
// <i> Only used when SL_ML_ENABLE_DYNAMIC_MODEL_LOAD is 1. -1 places the model after the linked
// <i> application image. Size layout in the SLC linker fragment must fit the model.
// <i> Default: -1
#define SL_ML_PROFILER_DEBUG_MODEL_BASE_ADDR                    (-1)

/** @endcond */

#endif // SL_ML_PROFILER_CONFIG_H

// <<< end of configuration section >>>
