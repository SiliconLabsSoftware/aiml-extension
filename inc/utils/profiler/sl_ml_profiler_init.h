/***************************************************************************//**
 * @file sl_ml_profiler_init.h
 * @brief Model profiler initialization (`ml_profiler` SLC component).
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
 * @defgroup ml_profiler ML Model Profiler
 * @brief On-device TensorFlow Lite Micro model profiling (per-operator timing, session metrics, optional debug packets).
 *
 * @details
 * Silicon Labs AIML exposes profiler firmware through SLC components. Add @c ml_profiler
 * to the project `.slcp`; hidden child components supply per-target device information,
 * the TFLM interpreter binding, the profiler engine, MVP counters, and optional linker
 * fragments.
 *
 * ## Build-time flow
 *
 * @verbatim
 *            Application .slcp
 *                 │
 *         ┌───────▼─────────────────┐
 *         │       ml_profiler       │
 *         │       (entrypoint)      │
 *         └───────┬─────────────────┘
 *                 │
 *         ┌───────▼─────────────────┐
 *         │ profiler initialization │
 *         └───────┬─────────────────┘
 *                 │
 *         ┌───────▼─────────────────┐
 *         │      platform port      │
 *         └───────┬─────────────────┘
 *                 │
 *         ┌───────▼─────────────────┐
 *         │  core profiler engine   │
 *         └───────┬─────────────────┘
 *                 │
 *         ┌───────▼─────────────────┐ 
 *         │    tflm integration     │
 *         └───────┬─────────────────┘
 *                 │
 *         ┌───────▼─────────────────┐
 *         │   profiler utilities    │
 *         └─────────────────────────┘
 * @endverbatim
 *
 * Exactly one @c ml_profiler_platform_series2, @c ml_profiler_platform_series3, or
 * @c ml_profiler_platform_si91x satisfies @c ml_profiler_implementation for the build target.
 * The virtual @c ml_profiler_tflm component is satisfied by one target-specific
 * implementation selected for the build.
 *
 * ## Runtime flow
 *
 * @verbatim
 *       Application start
 *                 │
 *         ┌───────▼─────────────┐
 *         │ Boot                │
 *         │ internal_app_init   │
 *         └───────┬─────────────┘
 *                 │
 *         ┌───────▼─────────────┐
 *         │ Profiler init       │
 *         │ sl_ml_profiler_init │
 *         └───────┬─────────────┘
 *                 │
 *         ┌───────▼─────────────┐
 *         │ Load TFLM model     │
 *         └───────┬─────────────┘
 *                 │
 *         ┌───────▼─────────────┐
 *         │ TFLM inference      │
 *         │ Invoke()            │
 *         └───────┬─────────────┘
 *                 │
 *         ┌───────▼─────────────┐
 *         │ Operator profiling  │
 *         │ BeginEvent/EndEvent │
 *         └───────┬─────────────┘
 *                 │
 *                 ▼
 *         ┌─────────────────────┐
 *         │ Profiler output     │
 *         │ VCOM or DCH         │
 *         └─────────────────────┘
 * @endverbatim
 *
 * @c sl_ml_profiler_init is registered on @c internal_app_init from the @c ml_profiler component.
 * Model load is application-specific (linked model or @ref sl_ml_profiler_tflm_load_dynamic when
 * dynamic load is enabled). When @c SL_ML_ENABLE_PROFILER_DEBUG_MSG is @c 1, metrics leave the
 * device on the debug channel (DCH) as binary packets for host tools; otherwise text goes to VCOM.
 *
 * Profiling engine, MVP counters, debug packets, and per-target TFLM wiring are internal SLC
 * components; they are not separate API reference modules (see child modules below for
 * application-facing setup, TFLM integration, and configuration).
 * @{ @}
 */

/***************************************************************************//**
 * @defgroup ml_profiler_init Profiler runtime
 * @ingroup ml_profiler
 * @brief Boot-time setup (`sl_ml_profiler_init`) and device or session metadata helpers (`sl_ml_profiler_*`).
 * @{ @}
 */

#ifndef SL_ML_PROFILER_INIT_H
#define SL_ML_PROFILER_INIT_H

#ifdef __cplusplus
extern "C" {
#endif

/***************************************************************************//**
 * Initialize profiler runtime state and the debug output channel.
 *
 * @ingroup ml_profiler_init
 *
 * @details When @c SL_ML_ENABLE_PROFILER_DEBUG_MSG is enabled, initializes sleeptimer and
 *          track UUIDs for the debug channel (DCH). Otherwise selects VCOM as the default iostream.
 ******************************************************************************/
void sl_ml_profiler_init(void);

#ifdef __cplusplus
}
#endif

#endif /* SL_ML_PROFILER_INIT_H */
