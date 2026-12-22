/***************************************************************************//**
 * @file sl_ml_mvp_counter.h
 * @brief MVP performance counter helpers for the profiler (RUN / STALL).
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
#ifndef SL_ML_MVP_COUNTER_H
#define SL_ML_MVP_COUNTER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Number of MVP performance counters tracked by the profiler (RUN, STALL). */
#define SL_ML_MVP_NUM_PERF_COUNTERS 2

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */

/***************************************************************************//**
 * @brief
 *    Configure MVP hardware perf counters (RUN/STALL) and clear software totals.
 ******************************************************************************/
void sli_ml_mvp_perfcnt_reset_all(void);
/***************************************************************************//**
 * @brief
 *    Pulse MVP program counter reset when MVP hardware is present.
 ******************************************************************************/
void sli_ml_mvp_progcnt_reset(void);
/***************************************************************************//**
 * @brief
 *    Read accumulated MVP RUN or STALL count from software shadow registers.
 *
 * @param[in] counter_id
 *    Counter index: 0 for RUN, 1 for STALL (`SL_ML_MVP_NUM_PERF_COUNTERS` is 2).
 *
 * @return
 *    Accumulated count for @p counter_id, or 0 when @p counter_id is out of range.
 ******************************************************************************/
uint32_t sli_ml_mvp_perfcnt_get(int counter_id);

#ifdef __cplusplus
}
#endif

namespace npu_toolkit {
/***************************************************************************//**
 * @brief
 *    Increment software MVP perf counter @p id by @p amount (MVP kernel hook).
 *
 * @param[in] id
 *    Counter index (0 = RUN, 1 = STALL).
 * @param[in] amount
 *    Increment added to the shadow counter.
 ******************************************************************************/
void sli_mvp_perfcnt_increment(unsigned int id, unsigned long amount);
} // namespace npu_toolkit

#ifdef __cplusplus
/***************************************************************************//**
 * @brief
 *    C++ entry for MVP perf counter increment used by generated kernel stubs.
 *
 * @param[in] id
 *    Counter index (0 = RUN, 1 = STALL).
 * @param[in] amount
 *    Increment added to the shadow counter.
 ******************************************************************************/
void sli_mvp_perfcnt_increment(unsigned id, uint32_t amount);
#endif

/** @endcond */

#endif // SL_ML_MVP_COUNTER_H
