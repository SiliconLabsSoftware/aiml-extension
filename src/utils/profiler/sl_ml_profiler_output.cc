/***************************************************************************//**
 * @file sl_ml_profiler_output.cc
 * @brief
 *   Debug-channel and console output helpers for @ref sl::ml::SilabsProfiler.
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

#include "sl_ml_silabs_profiler.h"
#include "sl_ml_profiler_debug_channel.h"
#include "sl_ml_profiler_platform.h"

#include <cinttypes>

namespace sl {
namespace ml {
#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG)
// =============================== INIT INFO ==========================================
/***************************************************************************//**
 * @brief
 *   Send unnamed top-level tracks (one core, one counter) to establish the
 *   track hierarchy roots.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_parent_tracks(void)
{
  // Start Processor core track without name (root)
  sl_ml_profiler_start_track_info_t core = {};
  core.has_parent = false;
  core.is_counter = false;
  core.processor_id = PARENT_TRACK_PROCESSOR_CORES; // Parent track for processor cores
  sli_ml_profiler_write_core_track_start(&core);

  // Start Counter track without name (root)
  sl_ml_profiler_start_track_info_t counter = {};
  counter.has_parent = false;
  counter.is_counter = true;
  counter.processor_id = PARENT_TRACK_PERFORMANCE_COUNTER; // Parent track for performance counters
  sli_ml_profiler_write_cnt_track_start(&counter);
}

/***************************************************************************//**
 * @brief
 *   Start processor-specific core track(s) with names.
 * @note
 *   Extend this function if additional processor cores are supported.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_core_tracks_start()
{
  // Start Processor core track with name (ARM Cortex-M33 example)
  sl_ml_profiler_start_track_info_t mcu_info = {};
  mcu_info.processor_id = map_mcu_to_processor_id(start_session_info.mcu_id);
  mcu_info.has_parent   = true;
  mcu_info.is_counter   = false;
  sli_ml_profiler_write_core_track_start(&mcu_info);
  if (start_session_info.accel_id != 0xFF)
  {
    // Start Accelerator core track with name (MVP example)
    sl_ml_profiler_start_track_info_t acc_info = {};
    acc_info.processor_id = map_accelerator_to_processor_id(start_session_info.accel_id);
    acc_info.has_parent   = true;
    acc_info.is_counter   = false;
    sli_ml_profiler_write_core_track_start(&acc_info);
  }

}
/***************************************************************************//**
 * @brief
 *    Close processor-core tracks and the core parent track on the debug channel.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_core_tracks_end()
{
    // End Processor core track with name (ARM Cortex-M33 example)
    sl_ml_profiler_end_track_info_t mcu_info = {};
    mcu_info.processor_id = map_mcu_to_processor_id(start_session_info.mcu_id);
    mcu_info.has_parent   = true;
    mcu_info.is_counter   = false;
    sli_ml_profiler_write_core_track_end(&mcu_info);
    // End Accelerator core track with name (MVP example)
    if (start_session_info.accel_id != 0xFF)
    {
      sl_ml_profiler_end_track_info_t acc_info = {};
      acc_info.processor_id = map_accelerator_to_processor_id(start_session_info.accel_id);
      acc_info.has_parent   = true;
      acc_info.is_counter   = false;
      sli_ml_profiler_write_core_track_end(&acc_info);
    }
    // End of parent core track
    sl_ml_profiler_end_track_info_t parent = {};
    parent.has_parent = false;
    parent.is_counter = false;
    parent.processor_id = PARENT_TRACK_PROCESSOR_CORES; // Parent track for processor cores
    sli_ml_profiler_write_core_track_end(&parent);
    // End of top level core track
}
/***************************************************************************//**
 * @brief
 *   Start named counter tracks (CPU frequency, energy consumption, memory).
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_cnt_tracks_start()
{
  // CPU frequency (MHz)
  sl_ml_profiler_start_track_info_t freq = {};
  freq.has_parent   = true;
  freq.is_counter   = true;
  freq.processor_id = COUNTER_TRACK_CPU_FREQ; // CPU frequency counter track start
  freq.counter_unit = SL_ML_COUNTER_UNIT_MHZ;
  sli_ml_profiler_write_cnt_track_start(&freq);

#ifdef SL_ML_ENABLE_ENERGY_PROFILING
  // Energy consumption (Joules)
  sl_ml_profiler_start_track_info_t energy = {};
  energy.has_parent   = true;
  energy.is_counter   = true;
  energy.processor_id = COUNTER_TRACK_ENERGY; // Energy counter track start
  energy.counter_unit = SL_ML_COUNTER_UNIT_JOULES;
  sli_ml_profiler_write_cnt_track_start(&energy);
#endif // SL_ML_ENABLE_ENERGY_PROFILING

  // Memory usage (KB)
  sl_ml_profiler_start_track_info_t memory = {};
  memory.has_parent   = true;
  memory.is_counter   = true;
  memory.processor_id = COUNTER_TRACK_RAM_USAGE; // RAM usage counter track start
  memory.counter_unit = SL_ML_COUNTER_UNIT_KB;
  sli_ml_profiler_write_cnt_track_start(&memory);
}
/***************************************************************************//**
 * @brief
 *    Close counter tracks and the performance-counter parent track on the debug channel.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_cnt_tracks_end()
{
    // CPU frequency (MHz)
    sl_ml_profiler_end_track_info_t freq = {};
    freq.has_parent   = true;
    freq.is_counter   = true;
    freq.processor_id = COUNTER_TRACK_CPU_FREQ; // CPU frequency counter track start
    sli_ml_profiler_write_cnt_track_end(&freq);

#ifdef SL_ML_ENABLE_ENERGY_PROFILING
    // Energy consumption (Joules)
    sl_ml_profiler_end_track_info_t energy = {};
    energy.has_parent   = true;
    energy.is_counter   = true;
    energy.processor_id = COUNTER_TRACK_ENERGY; // Energy counter track start
    sli_ml_profiler_write_cnt_track_end(&energy);
#endif // SL_ML_ENABLE_ENERGY_PROFILING

    // Memory usage (KB)
    sl_ml_profiler_end_track_info_t memory = {};
    memory.has_parent   = true;
    memory.is_counter   = true;
    memory.processor_id = COUNTER_TRACK_RAM_USAGE; // RAM usage counter track start
    sli_ml_profiler_write_cnt_track_end(&memory);

    // End of parent counter track
    sl_ml_profiler_end_track_info_t parent = {};
    parent.has_parent = false;
    parent.is_counter = true;
    parent.processor_id = PARENT_TRACK_PERFORMANCE_COUNTER; // Parent track for performance counters
    sli_ml_profiler_write_cnt_track_end(&parent);
}
#endif //SL_ML_ENABLE_PROFILER_DEBUG_MSG
// ============================ SESSION INFO ==========================================
/***************************************************************************//**
 * @brief
 *    Emit start-session metadata and open pftrace tracks (or print a console banner).
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_session_start() {
#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG)
    sli_ml_profiler_write_session_start(&start_session_info);
    sli_ml_profiler_emit_parent_tracks();
    sli_ml_profiler_emit_core_tracks_start();
    sli_ml_profiler_emit_cnt_tracks_start();
#else
    // Console-only fallback
    std::printf("\n=== SESSION START ===\n");
    std::printf("  Board Name   : %s\n", start_session_info.board_name);
    std::printf("  OPN          : %s\n", start_session_info.opn);
    std::printf("  Part Family  : %s\n", start_session_info.part_family);
    // std::printf("  Model Name   : %s\n", start_session_info.model_name);
    std::printf("  Flash (KB)   : %" PRIu16 "\n", start_session_info.flash_kb);
    std::printf("  RAM (KB)     : %" PRIu16 "\n", start_session_info.ram_kb);
    std::printf("  Arena (KB)   : %" PRIu16 "\n", start_session_info.arena_kb);
    std::printf("  MCU          : %s\n", map_mcu_id(start_session_info.mcu_id));
    std::printf("  Accelerator  : %s\n\n", map_accelerator_id(start_session_info.accel_id));
#endif
}
/***************************************************************************//**
 * @brief
 *    Emit end-session summary metrics to the debug channel or console.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_session_end()
{
#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG)
    sli_ml_profiler_write_session_end(&end_session_info);
#else // SL_ML_ENABLE_PROFILER_DEBUG_MSG
    printf("\n=== SESSION END ===\n");
    this->sli_ml_profiler_print_u32("  Total CPU Cycles    : ", end_session_info.total_num_cycles, "\n");
    this->sli_ml_profiler_print_u32("  Total Acc Cycles    : ", end_session_info.total_acc_cycles, "\n");
    this->sli_ml_profiler_print_u32("  Total Acc Stalls    : ", end_session_info.total_acc_stalls, "\n");
    this->sli_ml_profiler_print_u32("  Total Operations    : ", end_session_info.total_num_ops, "\n");
    this->sli_ml_profiler_print_u32("  Total MACs          : ", end_session_info.total_num_macs, "\n");
    printf("  Flash Used (KB)    : %" PRIu32 "\n", end_session_info.total_flash_used_kb);
    printf("  RAM Used (KB)      : %" PRIu32 "\n", end_session_info.total_ram_used_kb);
    printf("  Mean MAC/Cycle     : %.4f\n", end_session_info.mean_mac_per_cycle);
    printf("  Mean Inference (ms): %.4f\n", end_session_info.mean_inference_time_ms);
#ifdef SL_ML_ENABLE_ENERGY_PROFILING
    printf("  Energy (Joules)    : %.6f\n\n", end_session_info.energy_joules);
#endif // SL_ML_ENABLE_ENERGY_PROFILING

#endif // SL_ML_ENABLE_PROFILER_DEBUG_MSG
}
// ============================= COUNTER PACKET INFO ==========================================
/***************************************************************************//**
 * @brief
 *    Emit instantaneous counter samples (CPU MHz, RAM KiB, optional energy).
 *
 * @details
 *    Updates session peak RAM usage from @ref sli_ml_profiler_mem_kb before
 *    sending packets when the debug channel is enabled.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_counter()
{
  // Update max RAM usage in KB for the session info
  float current_ram_kb = sli_ml_profiler_mem_kb();
  if (end_session_info.total_ram_used_kb < current_ram_kb) {
      end_session_info.total_ram_used_kb = static_cast<uint32_t>(current_ram_kb);
  }
#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG)
  sl_ml_profiler_counter_pkt_info_t counter_pkt_info;

  // CPU frequency (MHz)
  counter_pkt_info.counter_value = sl_ml_profiler_cpu_hz() / 1'000'000.0f;
  counter_pkt_info.counter_unit  = SL_ML_COUNTER_UNIT_MHZ;
  sli_ml_profiler_write_counter(&counter_pkt_info);

#ifdef SL_ML_ENABLE_ENERGY_PROFILING
  // Energy (J) – placeholder until a real measurement is wired in
  counter_pkt_info.counter_unit  = SL_ML_COUNTER_UNIT_JOULES;
  counter_pkt_info.counter_value = 0.0f; // sli_ml_profiler_energy_j(cycles); // TODO
  sli_ml_profiler_write_counter(&counter_pkt_info);
#endif // SL_ML_ENABLE_ENERGY_PROFILING

  // Memory (KiB)
  counter_pkt_info.counter_unit  = SL_ML_COUNTER_UNIT_KB;
  counter_pkt_info.counter_value = static_cast<float>(current_ram_kb);
  sli_ml_profiler_write_counter(&counter_pkt_info);
#else
  // Print values when debug channel is disabled
  std::printf("\n=== COUNTER ===\n");
  std::printf("  CPU Frequency (MHz): %.2f\n", sl_ml_profiler_cpu_hz() / 1'000'000.0f);
#ifdef SL_ML_ENABLE_ENERGY_PROFILING
  std::printf("  Energy (J)       : %.6f\n", 0.0f);
#endif // SL_ML_ENABLE_ENERGY_PROFILING
  std::printf("  Memory (KiB)     : %.4f\n\n", current_ram_kb);
#endif
}
// ============================== EVENT INFO ==================================================
/***************************************************************************//**
 * @brief
 *    Emit per-operator start-event metadata to the debug channel or console.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_event_start()
{
#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG)
    sli_ml_profiler_write_event_start(&event_info);
#else // SL_ML_ENABLE_PROFILER_DEBUG_MSG
    printf("\n=== EVENT START: %s ===\n", event_info.function_name);
    printf("  Line Number      : %d\n", -1);
    printf("  Processor ID     : %s\n", map_mcu_id(start_session_info.mcu_id));
    printf("  Input Shape      : ");
    for (int i = 0; i < event_info.input_shape.n_dimensions; i++) {
        printf("%dx", event_info.input_shape.shape[i]);
    }
    printf("\n");
    printf("  Output Shape     : ");
    for (int i = 0; i < event_info.output_shape.n_dimensions; i++) {
        printf("%dx", event_info.output_shape.shape[i]);
    }
    printf("\n");
    printf("  Operator Number  : %d\n", operator_num_in_model_);
#endif //SL_ML_ENABLE_PROFILER_DEBUG_MSG
}
/***************************************************************************//**
 * @brief
 *    Print @p n with thousands separators (console fallback formatting).
 *
 * @param[in] n
 *    Unsigned 32-bit value to format.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_print_u32_ts(uint32_t n) {
    if (n < 1000) {
        printf("%" PRIu32, n);
        return;
    }
    sli_ml_profiler_print_u32_ts(n / 1000);
    printf(",%03" PRIu32, n % 1000);
}

/***************************************************************************//**
 * @brief
 *    Print @p n with optional leading and trailing text.
 *
 * @param[in] lead_str
 *    Text printed before the formatted number.
 * @param[in] n
 *    Unsigned 32-bit value to format.
 * @param[in] lag_str
 *    Text printed after the formatted number.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_print_u32(const char* lead_str, uint32_t n, const char* lag_str) {
    printf("%s", lead_str);
    sli_ml_profiler_print_u32_ts(n);
    printf("%s", lag_str);
}

/***************************************************************************//**
 * @brief
 *    Convert sleeptimer tick delta to human-readable time and print it.
 *
 * @param[in] str
 *    Label printed before the duration.
 * @param[in] wall_ticks
 *    Elapsed time in sleeptimer ticks.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_print_time(const char* str, uint32_t wall_ticks)
{
    uint32_t cpu_hz = sl_ml_profiler_cpu_hz();
    printf("  CPU core frequency: %.3f MHz\n", (float)cpu_hz / 1000000.0f);

    const uint32_t hz = sl_sleeptimer_get_timer_frequency();
    if (hz == 0u) {
        printf("%s(n/a)\n", str);
        return;
    }

    float duration = (float)wall_ticks / (float)hz;
    if (duration > 1.0f) {
        printf("%s%.03f s\n", str, duration);
    } else if (duration > 0.001f) {
        printf("%s%.03f ms\n", str, duration * 1000.0f);
    } else if (duration > 0.000001f) {
        printf("%s%.03f us\n", str, duration * 1000000.0f);
    } else {
        printf("%s0.000 s\n", str);
    }
}
/***************************************************************************//**
 * @brief
 *    Emit per-operator end-event metrics to the debug channel or console.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_emit_event_end()
{

#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG)
    sli_ml_profiler_write_event_end(&event_info);
#else // SL_ML_ENABLE_PROFILER_DEBUG_MSG
    printf("\n=== EVENT END: %s ===\n", event_info.function_name);
    this->sli_ml_profiler_print_u32("  CPU Cycles         : ", event_info.num_cpu_cycles, "\n");
    this->sli_ml_profiler_print_u32("  MVP Cycles         : ", event_info.num_mvp_cycles, "\n");
    this->sli_ml_profiler_print_u32("  MVP Stalls         : ", event_info.num_mvp_stalls, "\n");

    printf("  CPU Utilization   : %.2f%%\n", event_info.cpu_util_percent);
    printf("  Clock Rate (Hz)    : %.2f\n", event_info.clock_rate_hz);
    printf("  MAC/Cycle          : %.4f\n", event_info.mac_per_cycle);
#ifdef SL_ML_ENABLE_ENERGY_PROFILING
    printf("  Energy (Joules)    : %.6f\n", event_info.energy_joules);
#endif // SL_ML_ENABLE_ENERGY_PROFILING
    //printf("  Line Number        : %d\n", event_info.line_number);
    printf("  Processor ID       : %s\n", map_processor_id(event_info.processor_id));
    this->sli_ml_profiler_print_time("  Execution Time     : ", event_info.wall_ticks);
    printf("\n");

#endif // SL_ML_ENABLE_PROFILER_DEBUG_MSG
}

} // namespace ml
} // namespace sl
