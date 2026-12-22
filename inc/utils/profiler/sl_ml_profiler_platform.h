/***************************************************************************//**
 * @file sl_ml_profiler_platform.h
 * @brief Board-specific helpers for ML profiler metrics (memory, flash, clocks).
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

#ifndef SL_ML_PROFILER_PLATFORM_H
#define SL_ML_PROFILER_PLATFORM_H

#include <cstddef>
#include <cstdint>

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */
#if defined(__ICCARM__)
#pragma section=".data"
#pragma section=".bss"
#pragma section="CSTACK"
#pragma section="HEAP"
#pragma section=".text"
#pragma section=".rodata"
#pragma section=".data_init"
#define SL_ML_PROFILER_DATA_START  (static_cast<const char *>(__section_begin(".data")))
#define SL_ML_PROFILER_DATA_END    (static_cast<const char *>(__section_end(".data")))
#define SL_ML_PROFILER_BSS_START   (static_cast<const char *>(__section_begin(".bss")))
#define SL_ML_PROFILER_BSS_END     (static_cast<const char *>(__section_end(".bss")))
#define SL_ML_PROFILER_STACK_TOP   (static_cast<const char *>(__section_end("CSTACK")))
#define SL_ML_PROFILER_HEAP_LIMIT  (static_cast<const char *>(__section_end("HEAP")))
#else
extern char __data_start__[];
extern char __data_end__[];
extern char __bss_start__[];
extern char __bss_end__[];
extern char __HeapLimit[];
extern char __StackTop[];
extern "C" char ml_profiler_code_flash_end[];

#define SL_ML_PROFILER_DATA_START  (__data_start__)
#define SL_ML_PROFILER_DATA_END    (__data_end__)
#define SL_ML_PROFILER_BSS_START   (__bss_start__)
#define SL_ML_PROFILER_BSS_END     (__bss_end__)
#define SL_ML_PROFILER_STACK_TOP   (__StackTop)
#define SL_ML_PROFILER_HEAP_LIMIT  (__HeapLimit)
#endif
/** @endcond */

namespace sl {
namespace ml {

/***************************************************************************//**
 * @addtogroup ml_profiler_init
 * @{
 *
 * @details
 * Read board identity, memory capacity, heap usage, and CPU clock for profiler session
 * output. Exactly one device port is compiled per firmware image (`_SILICON_LABS_32B_SERIES_3`,
 * `_SILICON_LABS_32B_SERIES_2` from `em_device.h`, or `SL_BOARD_SI91X` for SiWx917).
 ******************************************************************************/

/***************************************************************************//**
 * @brief Return the first flash address after the linked firmware image.
 *
 * @details
 *   GCC/LLVM use `ml_profiler_code_flash_end` from the extra GNU linker fragment.
 *   IAR ILINK accepts only one `--config` (the SDK `linkerfile.icf`), so the
 *   equivalent is the maximum of `.text`, `.rodata`, and `.data_init` section
 *   ends (IAR has no `__etext`).
 *
 * @return One-past-last address of loaded RO / data-init in flash.
 ******************************************************************************/
inline uintptr_t sl_ml_profiler_code_flash_end()
{
#if defined(__ICCARM__)
  uintptr_t end = reinterpret_cast<uintptr_t>(__section_end(".text"));
  const uintptr_t rodata_end =
    reinterpret_cast<uintptr_t>(__section_end(".rodata"));
  const uintptr_t data_init_end =
    reinterpret_cast<uintptr_t>(__section_end(".data_init"));
  if (rodata_end > end) {
    end = rodata_end;
  }
  if (data_init_end > end) {
    end = data_init_end;
  }
  return end;
#else
  return reinterpret_cast<uintptr_t>(&ml_profiler_code_flash_end);
#endif
}

/***************************************************************************//**
 * @brief Read the device operating part number (OPN) for profiler session output.
 *
 * @details
 *   Series 3 and EFR32 builds return `PART_NUMBER` from the device headers. Series 3
 *   nominal flash/RAM sizes use `sl_hal_system_get_flash_size()` and
 *   `sl_hal_system_get_sram_size()` (KiB).
 *   SiWx917 builds map the CMSIS device part macro (for example `SIWG917M100MGTBA`)
 *   to an OPN string. The string is stored in the start-session packet and is not
 *   allocated at runtime.
 *
 * @return OPN string, or `nullptr` when the build target is not supported.
 ******************************************************************************/
const char *sl_ml_profiler_opn();

/***************************************************************************//**
 * @brief Read a short part-family name for profiler session output.
 *
 * @details
 *   Used with the OPN to describe the silicon family in host-side profiler tools
 *   (for example `SIxG3xx`, `EFR32`, or `SIW91X`).
 *
 * @return Family name string, or `nullptr` when the build target is not supported.
 ******************************************************************************/
const char *sl_ml_profiler_part_family();

/***************************************************************************//**
 * @brief Read nominal total flash size for the board, in KiB.
 *
 * @details
 *   This is device capacity for session metadata, not the same as
 *   @ref sli_ml_profiler_flash_used_kb(). Series 3 uses the HAL flash size API;
 *   EFR32 uses `SYSTEM_GetFlashSize()`; SiWx917 derives size from `__rom_length`.
 *
 * @return Flash capacity in KiB, or 0 when unknown.
 ******************************************************************************/
uint16_t sl_ml_profiler_flash_kb();

/***************************************************************************//**
 * @brief Read nominal total RAM size for the board, in KiB.
 *
 * @details
 *   Series 3 uses `SRAM_SIZE` when defined; EFR32 uses `SYSTEM_GetSRAMSize()`;
 *   SiWx917 estimates the span from linker `DATA_START` through `HEAP_LIMIT`.
 *
 * @return RAM capacity in KiB, or 0 when unknown.
 ******************************************************************************/
uint16_t sl_ml_profiler_ram_kb();

/***************************************************************************//**
 * @brief Estimate how much flash the current firmware image consumes, in KiB.
 *
 * @details
 *   Called when a profiling session completes for the end-session `total_flash_used_kb`
 *   field. Usage is `sl_ml_profiler_code_flash_end() - FLASH_BASE` (SiWx917
 *   uses `__rom_start` as the base) plus `sli_ml_profiler_debug_model_bytes()`
 *   when a dynamic TFL3 model is present.
 *
 * @return Occupied flash in KiB, or 0 when the target is not supported.
 ******************************************************************************/
uint32_t sli_ml_profiler_flash_used_kb();

/***************************************************************************//**
 * @brief Measure bytes currently allocated from the C heap.
 *
 * @return Heap usage in bytes, or 0 when heap tracking is unavailable.
 ******************************************************************************/
size_t sl_ml_profiler_heap_bytes();

/***************************************************************************//**
 * @brief Read the CPU core clock frequency in hertz.
 *
 * @details
 *   Used to convert DWT cycle counts to time and to output CPU frequency in
 *   profiler session results.
 *
 * @return Core clock in Hz, or 0 when the build target is not supported.
 ******************************************************************************/
uint32_t sl_ml_profiler_cpu_hz();

/** @} */

} // namespace ml
} // namespace sl

#endif // SL_ML_PROFILER_PLATFORM_H
