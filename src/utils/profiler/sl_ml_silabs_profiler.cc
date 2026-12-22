/***************************************************************************//**
 * @file sl_ml_silabs_profiler.cc
 * @brief Silabs model profiler class.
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
#if defined(SL_COMPONENT_CATALOG_PRESENT)
    #include "sl_component_catalog.h"
#endif

#include "sl_ml_silabs_profiler.h"
#include <stdlib.h>
#include "em_device.h"
#include <inttypes.h>

namespace sl {
namespace ml {
/***************************************************************************//**
 * @brief
 *    Default constructor for @ref sl::ml::SilabsProfiler.
 *
 * @details
 *    Initializes internal counters and state used to accumulate profiling
 *    statistics (CPU cycles, MVP counts, and operation index). Does not
 *    allocate or create any interpreter or arena.
 ******************************************************************************/
SilabsProfiler::SilabsProfiler()
    : operation_index_(0)
    , number_of_inferences_(0)
    , number_operators_model_(0)
    , operator_num_in_model_(0) {}

/***************************************************************************//**
 * @brief
 *    Destructor for @ref sl::ml::SilabsProfiler.
 ******************************************************************************/
SilabsProfiler::~SilabsProfiler() = default;
/***************************************************************************//**
 * @brief
 *    Called by the MicroInterpreter at the start of an operation.
 *
 * @param[in] tag
 *    Human-readable name for the profiled operation.
 *
 * @return
 *    Event handle (unused; currently always 0).
 ******************************************************************************/
uint32_t SilabsProfiler::BeginEvent(const char* tag) {

    op_name_ = tag;
    sli_ml_profiler_metrics_reset();
    sli_ml_profiler_evt_start_fill();
    // Prepare counter track info to debug channel
    sli_ml_profiler_emit_counter();
    // Prepare start event info to debug channel
    sli_ml_profiler_emit_event_start();
    sli_ml_profiler_evt_cnt_begin();
    return 0;
}
/***************************************************************************//**
 * @brief
 *    Called by the MicroInterpreter at the end of an operation.
 *
 * @details
 *    Computes elapsed CPU cycles since @ref BeginEvent, accumulates per-run and
 *    session statistics, and emits debug-channel packets when enabled.
 *
 * @param[in] event_handle
 *    Handle returned from @ref BeginEvent (ignored).
 ******************************************************************************/
void SilabsProfiler::EndEvent(uint32_t event_handle) {
    (void)event_handle;

    // ******** do not move this line ***************
    sli_ml_profiler_evt_cnt_end();
    // Prepare end event info to debug channel
    // This should be called immediately.
    sli_ml_profiler_emit_event_end();
    // Prepare counter track info to debug channel
    sli_ml_profiler_emit_counter();
    sli_ml_profiler_session_end_fill();
    operation_index_++;
}

} // namespace ml
} // namespace sl
