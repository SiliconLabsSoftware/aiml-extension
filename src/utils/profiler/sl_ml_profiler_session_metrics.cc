/***************************************************************************//**
 * @file sl_ml_profiler_session_metrics.cc
 * @brief Computes counter metrics.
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
#include "sl_ml_silabs_profiler.h"
#include "sl_ml_profiler_platform.h"
#include <cstddef>
#include <cstdint>
#include <cstdio>  // printf in non-debug builds
#include <cstring>
#include <stdint.h>
#include "sl_ml_mvp_counter.h"
#include "em_device.h"
#if defined(SL_COMPONENT_CATALOG_PRESENT)
#include "sl_component_catalog.h"
#endif
// If you use Silicon Labs sleeptimer:
// If you don't have sleeptimer, use your always-on timer instead and
// provide equivalents for WALL_TICKS_NOW() and WALL_TICKS_PER_SEC().
#define WALL_TICKS_NOW()        sl_sleeptimer_get_tick_count64()
#define WALL_TICKS_PER_SEC()    sl_sleeptimer_get_timer_frequency()

#ifdef SL_ML_ENABLE_ENERGY_PROFILING
/***************************************************************************//**
 * @brief Electric model constants used for energy measurement(TODO : Not used now).
 ******************************************************************************/
constexpr float UA_PER_MHZ_ACTIVE = 49.1f; // microamps per MHz (active)
constexpr float STATIC_MA         = 0.0f;  // baseline static current (mA)
constexpr float VOLTAGE_V         = 3.3f;  // supply voltage (V)
#endif // SL_ML_ENABLE_ENERGY_PROFILING

namespace sl {
namespace ml {

//====================================RESET/INIT METRICS============================
/***************************************************************************//**
 * @brief
 *    Clear per-op state and emit start-session on the first operator.
 *
 * @return
 *    `false` when @c model_profiler is not set; otherwise `true`.
 ******************************************************************************/
bool SilabsProfiler::sli_ml_profiler_metrics_reset()
{
    // get subgraph and operator
    if (!model_profiler) return false;
    // set values to 0
    memset(&event_info, 0, sizeof(sl_ml_profiler_event_info_t));

    const tflite::SubGraph* subgraph = model_profiler->subgraphs()->Get(0);

    number_operators_model_ = subgraph->operators()->size(); // stored in profiler class member
    if (number_operators_model_ != 0 ){
        operator_num_in_model_ = operation_index_%number_operators_model_; // stored in profiler class member
    }
    // reset session info for every sample
    // For every sample reset counters to 0 except enargy and mean inference
    if (operator_num_in_model_ == 0)
    {
        end_session_info.total_num_cycles      = 0;
        end_session_info.total_num_stalls      = 0;
        end_session_info.total_acc_cycles      = 0;
        end_session_info.total_acc_stalls      = 0;
        end_session_info.total_num_ops         = 0;
        end_session_info.total_num_macs        = 0;
        end_session_info.total_flash_used_kb   = 0;
        end_session_info.total_ram_used_kb     = 0;
        end_session_info.mean_mac_per_cycle    = 0.0f;
    }
    // Reset energy and inference when session start only
    if (operation_index_ == 0)
    {
      end_session_info.total_wall_ticks      = 0;
#ifdef SL_ML_ENABLE_ENERGY_PROFILING
        end_session_info.energy_joules         = 0.0f;
#endif // SL_ML_ENABLE_ENERGY_PROFILING
        // Emit start session info to debug channel
        start_session_info = {};
        sli_ml_profiler_session_start_fill(&start_session_info);
        sli_ml_profiler_emit_session_start();
    }

    return true;
}

//====================================START SESSION INFO=======================

/***************************************************************************//**
 * @brief
 *    Map CPUID part number to a Cortex-M name string.
 *
 * @return
 *    Core name string for the current part number, or a generic fallback.
 ******************************************************************************/
const char* SilabsProfiler::sli_ml_profiler_core_name(void)
{
  // CMSIS: SCB->CPUID holds implementer/part number for the core.
  // PartNo field = bits [15:4].
  //   0xC24 -> Cortex-M4
  //   0xD21 -> Cortex-M33
  uint32_t cpuid  = SCB->CPUID;
  uint32_t partno = (cpuid >> 4) & 0xFFFu;

  switch (partno) {
    case 0xC24: return "Cortex-M4";
    case 0xD21: return "Cortex-M33";
    default:    return "Cortex-M"; // Fallback (unknown M-profile)
  }
}
/***************************************************************************//**
 * @brief
 *    Return MCU id from `__CORTEX_M` when defined.
 *
 * @return
 *    @c SL_ML_MCU_ID_ARM_CORTEX_M33, @c SL_ML_MCU_ID_ARM_CORTEX_M4, or invalid when unknown.
 ******************************************************************************/
sl_ml_mcu_id_t SilabsProfiler::sli_ml_profiler_mcu_id(void)
{
#if defined(__CORTEX_M)
  // Prefer compile-time if available (CMSIS defines __CORTEX_M = 4 or 33)
#  if   (__CORTEX_M == 33U)
  return SL_ML_MCU_ID_ARM_CORTEX_M33;//"Cortex-M33";
#  elif (__CORTEX_M == 4U)
  return SL_ML_MCU_ID_ARM_CORTEX_M4;//"Cortex-M4";
#  else
  return SL_ML_MCU_ID_INVALID;//sli_ml_profiler_core_name();
#  endif
#else
  return SL_ML_MCU_ID_INVALID;//sli_ml_profiler_core_name();
#endif
}
/***************************************************************************//**
 * @brief Detect MVP (or other) accelerator id for session metadata.
 ******************************************************************************/
sl_ml_accelerator_id_t SilabsProfiler::sli_ml_profiler_accel_id(void)
{
  const char* accelerator_name = sl_ml_profiler_get_accelerator_name();
  if (accelerator_name != nullptr) {
    constexpr size_t k_mvpv1_name_len = sizeof("mvpv1") - 1U;
    if ((std::strncmp(accelerator_name, "mvpv1", k_mvpv1_name_len) == 0 &&
         accelerator_name[k_mvpv1_name_len] == '\0') ||
        (std::strncmp(accelerator_name, "MVPv1", k_mvpv1_name_len) == 0 &&
         accelerator_name[k_mvpv1_name_len] == '\0')) {
      mvp_counter_enabled = true;
      return SL_ML_ACCELERATOR_ID_MVPv1;
    }
  }
  return SL_ML_ACCELERATOR_ID_INVALID;
}

/***************************************************************************//**
 * @brief Fill start-session fields (board, MCU, arena, platform memory sizes).
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_session_start_fill(sl_ml_profiler_start_session_info_t* info)
{
  // Initialize defaults
  *info = {};
#ifdef SL_BOARD_NAME
  info->board_name  = SL_BOARD_NAME;
#else
  info->board_name  = "NA";
#endif
  info->model_name  = "NA";
  info->flash_kb    = 0;
  info->ram_kb      = 0;
  info->arena_kb    = 0;
  {
    float arena_kb_value = static_cast<float>(interpreter_profiler->arena_used_bytes() / 1024.0f);
    if (arena_kb_value < 1.0f && arena_kb_value > 0.0f) {
      arena_kb_value = 1.0f;
    }
    else if (arena_kb_value > UINT16_MAX) {
      arena_kb_value = UINT16_MAX;
    }
    info->arena_kb = static_cast<uint16_t>(arena_kb_value);
  }
  // mcu ID
  info->mcu_id      = sli_ml_profiler_mcu_id();
  // accelerator name
  info->accel_id    = sli_ml_profiler_accel_id();
  info->opn         = sl_ml_profiler_opn();
  info->part_family = sl_ml_profiler_part_family();
  info->flash_kb    = sl_ml_profiler_flash_kb();
  info->ram_kb      = sl_ml_profiler_ram_kb();
}

//======================================END SESSION METRICS==================================
/***************************************************************************//**
 * @brief Aggregate per-operator metrics and finalize the session after N inferences.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_session_end_fill()
{
    end_session_info.total_num_cycles += event_info.num_cpu_cycles;
    end_session_info.total_acc_cycles += event_info.num_mvp_cycles;
    end_session_info.total_acc_stalls += event_info.num_mvp_stalls;
    end_session_info.total_wall_ticks += event_info.wall_ticks;
    end_session_info.total_num_ops += event_info.ops;
    end_session_info.total_num_macs += event_info.macs;
    //end_session_info.total_ram_used_kb = 0; updated in sli_ml_profiler_emit_counter()
    end_session_info.mean_mac_per_cycle += event_info.mac_per_cycle;
#ifdef SL_ML_ENABLE_ENERGY_PROFILING
    end_session_info.energy_joules += event_info.energy_joules;
#endif // SL_ML_ENABLE_ENERGY_PROFILING
    // Check if end of inference
    if (number_operators_model_ > 0u
        && (number_operators_model_ - 1u) == operator_num_in_model_) {
        number_of_inferences_++;
        operator_num_in_model_ = 0;
        // Finalize averages for the inference
        if (number_of_inferences_ == SL_NUMBER_OF_SAMPLES_TO_PROCESS) {

            const uint32_t wall_hz = WALL_TICKS_PER_SEC();
            // Total flash using
            end_session_info.total_flash_used_kb = sli_ml_profiler_flash_used_kb();
            if (wall_hz > 0u) {
              end_session_info.mean_inference_time_ms =
                  (static_cast<float>(end_session_info.total_wall_ticks) * 1000.0f)
                  / (static_cast<float>(wall_hz)
                     * static_cast<float>(SL_NUMBER_OF_SAMPLES_TO_PROCESS));
            }
            // Energy consumption
#ifdef SL_ML_ENABLE_ENERGY_PROFILING
            end_session_info.energy_joules = end_session_info.energy_joules /
                                            static_cast<float>(SL_NUMBER_OF_SAMPLES_TO_PROCESS);
#endif // SL_ML_ENABLE_ENERGY_PROFILING
            // mean MAC - combine multiplications
            const float divisor = static_cast<float>(SL_NUMBER_OF_SAMPLES_TO_PROCESS * number_operators_model_);
            end_session_info.mean_mac_per_cycle = end_session_info.mean_mac_per_cycle / divisor;

            // prepare end track info to debug channel
#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG)
            sli_ml_profiler_emit_cnt_tracks_end();
            sli_ml_profiler_emit_core_tracks_end();
#endif //SL_ML_ENABLE_PROFILER_DEBUG_MSG

            // Prepare end session info to debug channel
            sli_ml_profiler_emit_session_end();
#if (SL_ML_ENABLE_DYNAMIC_BUFFER_ALLOCATION == 1)
            sli_ml_profiler_tflm_release_dynamic();
#endif
            exit(1);
        }
    }
}

//====================================COUNTER INFO=================================
/***************************************************************************//**
 * @brief Return byte size of the linker `.data` region.
 ******************************************************************************/
size_t SilabsProfiler::sli_ml_profiler_data_bytes()
{
  return static_cast<size_t>(SL_ML_PROFILER_DATA_END - SL_ML_PROFILER_DATA_START);
}
/***************************************************************************//**
 * @brief Return byte size of the linker `.bss` region.
 ******************************************************************************/
size_t SilabsProfiler::sli_ml_profiler_bss_bytes()
{
  return static_cast<size_t>(SL_ML_PROFILER_BSS_END - SL_ML_PROFILER_BSS_START);
}
/***************************************************************************//**
 * @brief Return stack bytes used between current MSP and linker stack top.
 ******************************************************************************/
size_t SilabsProfiler::sli_ml_profiler_stack_bytes()
{
  const uintptr_t sp_val = static_cast<uintptr_t>(__get_MSP());
  const uintptr_t top    = reinterpret_cast<uintptr_t>(SL_ML_PROFILER_STACK_TOP);
  if (sp_val >= top) {
    return 0;
  }
  return static_cast<size_t>(top - sp_val);
}

/***************************************************************************//**
 * @brief Add data, bss, heap, and stack usage and return total KiB.
 ******************************************************************************/
float SilabsProfiler::sli_ml_profiler_mem_kb() {
  std::size_t total_b = sli_ml_profiler_data_bytes()
                      + sli_ml_profiler_bss_bytes()
                      + sl_ml_profiler_heap_bytes()
                      + sli_ml_profiler_stack_bytes();
  return (total_b / 1024.0f);
}

#ifdef SL_ML_ENABLE_ENERGY_PROFILING
/***************************************************************************//**
 * @brief Estimate active current (A) from CPU frequency.
 * @param cpu_hz CPU frequency in Hz.
 * @return Estimated active current in amperes.
 ******************************************************************************/
float SilabsProfiler::sli_ml_profiler_active_current_a(std::uint32_t cpu_hz) {
  const float cpu_ma = (UA_PER_MHZ_ACTIVE * (cpu_hz / 1e6f)) / 1000.0f;
  return (cpu_ma + STATIC_MA) / 1000.0f;
}
#endif // SL_ML_ENABLE_ENERGY_PROFILING

#ifdef SL_ML_ENABLE_ENERGY_PROFILING
/***************************************************************************//**
 * @brief Convert cycles to energy (J).
 * @param delta_cycles Elapsed cycles.
 * @return Energy in joules.
 ******************************************************************************/
float SilabsProfiler::sli_ml_profiler_energy_j(std::uint32_t delta_cycles) {
  const std::uint32_t cpu_hz  = sl_ml_profiler_cpu_hz();
  const float         hz_safe = cpu_hz ? static_cast<float>(cpu_hz) : 1.0f;
  const float         duration_s = static_cast<float>(delta_cycles) / hz_safe;
  return duration_s * sli_ml_profiler_active_current_a(cpu_hz) * VOLTAGE_V;
}
#endif // SL_ML_ENABLE_ENERGY_PROFILING

//=================================END EVENT INFO==================================
/***************************************************************************//**
 * @brief Enable DWT CYCCNT if not already enabled.
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_dwt_enable(void)
{
#if defined(__arm__) || defined(__ICCARM__) || defined(__ARM_ARCH)
  // Enable trace block (needed for DWT)
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

  // Start the cycle counter if it's not already running
  if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0u) {
    DWT->CYCCNT = 0u;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
  }
#endif
}
/***************************************************************************//**
 * @brief
 *    Read the DWT cycle counter when available.
 *
 * @return
 *    Value of `CYCCNT`, or 0 when the DWT cycle counter is disabled.
 ******************************************************************************/
uint32_t SilabsProfiler::sli_ml_profiler_cpu_cycles()
{
#ifdef __arm__
    auto DWT_CYCCNT_REG ((const volatile uint32_t*)0xE0001004UL); // DWT->CYCCNT
    auto CORE_DEBUG_DEMCR = ((volatile uint32_t*)0xE000EDFC); // CoreDebug->DEMCR
    *CORE_DEBUG_DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    return *DWT_CYCCNT_REG;
#elif defined(__ICCARM__) || defined(__ARM_ARCH)
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0u) {
      DWT->CYCCNT = 0u;
      DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
    }
    return DWT->CYCCNT;
#else
  return 0; // CPU cycles on Windows/Linux don't make sense, so just return 0
#endif
}
/***************************************************************************//**
 * @brief Call at beginEvent().
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_evt_cnt_begin()
{
  sli_ml_profiler_dwt_enable();
  if (mvp_counter_enabled) {
    sli_ml_mvp_perfcnt_reset_all();
    sli_ml_mvp_progcnt_reset();
  }

  cpu_cnt_start = sli_ml_profiler_cpu_cycles(); // DWT->CYCCNT;
  wall_tick_start_ = WALL_TICKS_NOW();
}

/***************************************************************************//**
 * @brief Call at endEvent(); returns CPU utilization percentage in [0, 100].
 ******************************************************************************/
void SilabsProfiler::sli_ml_profiler_evt_cnt_end()
{
  const uint64_t wall_end = WALL_TICKS_NOW();
  uint32_t cyccnt_end   = sli_ml_profiler_cpu_cycles(); //DWT->CYCCNT;
  mvp_instructions = 0;
  mvp_stall_cycles = 0;
  if (mvp_counter_enabled) {
    mvp_instructions = sli_ml_mvp_perfcnt_get(0);
    if (mvp_instructions > 0) {
      mvp_stall_cycles = sli_ml_mvp_perfcnt_get(1);
    }
  }

  // Unsigned subtraction handles CYCCNT wraparound (mod 2^32)
  uint32_t cpu_cycles_cnt  = (cyccnt_end - cpu_cnt_start);
  const uint64_t wall_delta64 = wall_end - wall_tick_start_;
  wall_ticks_delta_ = (wall_delta64 > UINT32_MAX)
                          ? UINT32_MAX
                          : static_cast<uint32_t>(wall_delta64);
  float cpu_pct;
  uint32_t cpu_freq = sl_ml_profiler_cpu_hz();
  float busy_s = (cpu_freq > 0u)
                     ? ((float)cpu_cycles_cnt / (float)cpu_freq)
                     : 0.0f;
  if (wall_ticks_delta_ == 0u) {
     cpu_pct =  0.0f;
  }
  else{
    float wall_s = (float)wall_ticks_delta_ / (float)WALL_TICKS_PER_SEC();
    cpu_pct = (busy_s / wall_s) * 100.0;
    if (cpu_pct < 0.0)   cpu_pct = 0.0;
    if (cpu_pct > 100.0) cpu_pct = 100.0;
  }

  event_info.wall_ticks = wall_ticks_delta_;
  event_info.num_cpu_cycles = cpu_cycles_cnt;
  event_info.num_cpu_stalls = 0; // TODO

  event_info.num_mvp_cycles = mvp_instructions;
  event_info.num_mvp_stalls = mvp_stall_cycles;

  event_info.cpu_util_percent = cpu_pct;
  event_info.clock_rate_hz = (float)cpu_freq;
  // Per cycle MACs
  if (mvp_instructions > 0) {
    event_info.mac_per_cycle = event_info.macs / static_cast<float>(mvp_instructions);
  }
  else {
    event_info.mac_per_cycle = 0.0f;
  }

#ifdef SL_ML_ENABLE_ENERGY_PROFILING
  event_info.energy_joules = 0.0; //sli_ml_profiler_energy_j(cpu_cycles_cnt); // TODO
#endif // SL_ML_ENABLE_ENERGY_PROFILING
}

} // namespace ml
} // namespace sl
