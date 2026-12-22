/***************************************************************************//**
 * @file sl_ml_profiler_platform_si91x.cc
 * @brief Profiler platform helpers for SiWx917 (Si91x) devices.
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
#include "sl_ml_profiler_platform.h"
#include "sl_ml_profiler_si91x_opn.h"
#include "sl_ml_profiler_tflm.h"
#include "system_si91x.h"

#include <cstddef>
#include <cstdint>

#if defined(SL_COMPONENT_CATALOG_PRESENT)
#include "sl_component_catalog.h"
#endif
#if defined(SL_CATALOG_FREERTOS_KERNEL_PRESENT) && defined(SL_CATALOG_SL_SI91X_MEMORY_MANAGER_PRESENT)
#include "sl_si91x_memory_manager.h"
#endif

extern char __rom_start[];
extern char __rom_length[];

#if defined(__GNUC__)
extern "C" {
extern char __HeapBase;
void* _sbrk(int incr);
}
#endif

namespace sl {
namespace ml {

/***************************************************************************//**
 * @brief Clamp a KiB count to `uint16_t` for start-session packet fields.
 ******************************************************************************/
static uint16_t clamp_u16(uintptr_t value)
{
  return (value > UINT16_MAX) ? UINT16_MAX : static_cast<uint16_t>(value);
}

/***************************************************************************//**
 * @brief Return OPN for SiWx917 (CMSIS device part macro from the SDK).
 ******************************************************************************/
const char *sl_ml_profiler_opn()
{
  return sli_ml_profiler_si91x_opn_cstr();
}

/***************************************************************************//**
 * @brief Return part-family label `SIW91X` for profiler session output.
 ******************************************************************************/
const char *sl_ml_profiler_part_family()
{
  return "SIW91X";
}

/***************************************************************************//**
 * @brief Return nominal flash capacity in KiB from linker symbol `__rom_length`.
 ******************************************************************************/
uint16_t sl_ml_profiler_flash_kb()
{
  const uintptr_t rom_size = reinterpret_cast<uintptr_t>(__rom_length);
  return clamp_u16(rom_size / 1024);
}

/***************************************************************************//**
 * @brief Return nominal RAM capacity in KiB from linker `DATA` through `HEAP` span.
 ******************************************************************************/
uint16_t sl_ml_profiler_ram_kb()
{
  const uintptr_t ram_base = reinterpret_cast<uintptr_t>(SL_ML_PROFILER_DATA_START);
  const uintptr_t ram_top  = reinterpret_cast<uintptr_t>(SL_ML_PROFILER_HEAP_LIMIT);
  return clamp_u16((ram_top - ram_base) / 1024);
}

/***************************************************************************//**
 * @brief Return firmware (+ appended model) flash usage in KiB.
 ******************************************************************************/
uint32_t sli_ml_profiler_flash_used_kb()
{
  const uintptr_t flash_base = reinterpret_cast<uintptr_t>(__rom_start);
  const uintptr_t image_end  = sl_ml_profiler_code_flash_end();
  uint32_t used_bytes        = 0;

  if (image_end > flash_base) {
    used_bytes = static_cast<uint32_t>(image_end - flash_base);
  }
  used_bytes += sli_ml_profiler_debug_model_bytes();
  return used_bytes / 1024u;
}

/***************************************************************************//**
 * @brief Return core CPU frequency in Hz via `ml_get_cpu_clock_frequency()`.
 ******************************************************************************/
uint32_t sl_ml_profiler_cpu_hz()
{
  return system_clocks.soc_clock;
}

/***************************************************************************//**
 * @brief Return bytes allocated from the newlib heap (`_sbrk`) on bare-metal SiWx917.
 ******************************************************************************/
size_t sl_ml_profiler_heap_bytes()
{
#if defined(SL_CATALOG_FREERTOS_KERNEL_PRESENT) && defined(SL_CATALOG_SL_SI91X_MEMORY_MANAGER_PRESENT)
  return sl_si91x_memory_get_used_heap_size();
#elif defined(__GNUC__) && !defined(SL_CATALOG_MEMORY_MANAGER_PRESENT)
  // Profiler firmware is typically bare-metal: `sl_si91x_memory_get_used_heap_size()`
  // is FreeRTOS-only. newlib `malloc` grows the heap via `memory_manager_region` `_sbrk`.
  void* const break_ptr = _sbrk(0);
  if (break_ptr != nullptr && break_ptr != reinterpret_cast<void*>(-1)) {
    const uintptr_t heap_base = reinterpret_cast<uintptr_t>(&__HeapBase);
    const uintptr_t heap_end  = reinterpret_cast<uintptr_t>(break_ptr);
    if (heap_end > heap_base) {
      return static_cast<size_t>(heap_end - heap_base);
    }
  }
#endif
  return 0;
}

} // namespace ml
} // namespace sl
