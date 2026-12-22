/***************************************************************************//**
 * @file sl_ml_profiler_platform_series3.cc
 * @brief Profiler platform helpers for Series 3 (EFR32) devices.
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
#include "em_device.h"
#include "sl_hal_system.h"
#include "sl_ml_profiler_platform.h"
#include "sl_ml_profiler_tflm.h"

#include <cstddef>
#include <cstdint>

#if defined(SL_COMPONENT_CATALOG_PRESENT)
#include "sl_component_catalog.h"
#endif
#if defined(SL_CATALOG_MEMORY_MANAGER_PRESENT)
#include "sl_memory_manager.h"
#endif

#if defined(__GNUC__)
extern "C" {
extern char __HeapBase;
void* _sbrk(int incr);
}
#endif

namespace sl {
namespace ml {

/***************************************************************************//**
 * @brief Return OPN for Series 3 (`PART_NUMBER` from `em_device.h`).
 ******************************************************************************/
const char *sl_ml_profiler_opn()
{
  return PART_NUMBER;
}

/***************************************************************************//**
 * @brief Return part-family label `SIxG3xx` for profiler session output.
 ******************************************************************************/
const char *sl_ml_profiler_part_family()
{
  return "SIxG3xx";
}

/***************************************************************************//**
 * @brief Return nominal flash capacity in KiB via `sl_hal_system_get_flash_size()`.
 ******************************************************************************/
uint16_t sl_ml_profiler_flash_kb()
{
  return sl_hal_system_get_flash_size();
}

/***************************************************************************//**
 * @brief Return nominal RAM capacity in KiB via `sl_hal_system_get_sram_size()`.
 ******************************************************************************/
uint16_t sl_ml_profiler_ram_kb()
{
  return sl_hal_system_get_sram_size();
}

/***************************************************************************//**
 * @brief Return firmware (+ appended model) flash usage in KiB.
 ******************************************************************************/
uint32_t sli_ml_profiler_flash_used_kb()
{
  const uintptr_t flash_base = static_cast<uintptr_t>(FLASH_BASE);
  const uintptr_t image_end  = sl_ml_profiler_code_flash_end();
  uint32_t used_bytes        = 0;

  if (image_end > flash_base) {
    used_bytes = static_cast<uint32_t>(image_end - flash_base);
  }
  used_bytes += sli_ml_profiler_debug_model_bytes();
  return used_bytes / 1024u;
}

/***************************************************************************//**
 * @brief Return core CPU frequency in Hz via `SystemCoreClockGet()`.
 ******************************************************************************/
uint32_t sl_ml_profiler_cpu_hz()
{
  return SystemCoreClockGet();
}

/***************************************************************************//**
 * @brief Return bytes in use on the C heap (memory manager or newlib `_sbrk`).
 ******************************************************************************/
size_t sl_ml_profiler_heap_bytes()
{
#if defined(SL_CATALOG_MEMORY_MANAGER_PRESENT)
  return static_cast<size_t>(sl_memory_get_used_heap_size());
#elif defined(__GNUC__)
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
