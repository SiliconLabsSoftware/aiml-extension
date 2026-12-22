/***************************************************************************//**
 * @file model_profiler.cc
 * @brief TFLM model profiler.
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
#include <cinttypes>
#include <cstdio>
#include <cstring>

#include "em_device.h"

#include "sl_ml_mvp_counter.h"
#include "sl_nn_util.h"
#include "sl_sleeptimer.h"

#if defined(SL_COMPONENT_CATALOG_PRESENT)
#include "sl_component_catalog.h"
#endif

#include "model_profiler.h"
#include "energy_profiling_utils.hpp"
#include "profiler_utils.h"

//#define SL_PRINT_MATRIX_DATA                 // Harvest matrix data while profiling.
//#define SL_PRINT_MATRIX_DATA_HUMAN_READABLE

namespace {
const tflite::Model *model = nullptr;

/***************************************************************************//**
 * @brief Print an unsigned integer with thousand separators.
 ******************************************************************************/
void sli_ui32_print_ts(uint32_t n)
{
  if (n < 1000) {
    printf("%" PRIu32, n);
    return;
  }
  sli_ui32_print_ts(n / 1000);
  printf(",%03" PRIu32, n % 1000U);
}

/***************************************************************************//**
 * @brief Print a labeled unsigned integer with thousand separators.
 ******************************************************************************/
void sli_print_ui32(const char *lead_str, uint32_t n, const char *lag_str)
{
  printf("%s", lead_str);
  sli_ui32_print_ts(n);
  printf("%s", lag_str);
}

/***************************************************************************//**
 * @brief Print a duration represented by sleeptimer ticks.
 ******************************************************************************/
static void sli_print_wall_time_total(const char *str, uint64_t wall_ticks)
{
  uint32_t hz = sl_sleeptimer_get_timer_frequency();
  if (hz == 0U) {
    printf("%s(n/a)\n", str);
    return;
  }
  double duration = (double)wall_ticks / (double)hz;
  if (duration > 1.0) {
    printf("%s%.02f s\n", str, duration);
  } else if (duration > 0.001) {
    printf("%s%.02f ms\n", str, duration * 1000.0);
  } else if (duration > 0.000001) {
    printf("%s%.02f us\n", str, duration * 1000000.0);
  } else {
    printf("%s0.00 s\n", str);
  }
}

#if defined(SL_PRINT_MATRIX_DATA)
/***************************************************************************//**
 * @brief Print a three-dimensional unsigned 8-bit matrix.
 *
 *  Memory layout of 3x3x3 (HEIGHT x WIDTH x DEPTH) matrix.
 *
 *             Matrix "view"        Corresponding memory addresses
 *              -------
 *              | | | |  X = 0               0 1 2
 *       Y = 0  | | | |  X = 1               3 4 5
 *              | | | |  X = 2               6 7 8
 *              -------
 *              | | | |  X = 0
 *       Y = 1  | | | |  X = 1               ...
 *              | | | |  X = 2
 *              -------
 *              | | | |  X = 0
 *       Y = 2  | | | |  X = 1
 *              | | | |  X = 2              24 25 26
 *              -------
 *
 *               ^ ^ ^
 *               | | |
 *
 *       Ch      0 1 2  (Ch = Channel)
 *
 *       Offset(x,y,ch) = (depth * width * y) + (depth * x) + ch
 *                      = (((width * y) + x) * depth) + ch
 *
 ******************************************************************************/
void print_matrix_3d_u8(int height, int width, int depth, const uint8_t *data)
{
  uint8_t val;

#if defined(SL_PRINT_MATRIX_DATA_HUMAN_READABLE)
  // Print matrix data in human readable format channel by channel.
  for (int ch = 0; ch < depth; ch++) {
    printf("//   Channel = %d,  Y = 0..%d,  X = 0..%d ->\n", ch, height - 1, width - 1);
    for (int y = 0; y < height; y++) {
      for (int x = 0; x < width; x++) {
        int index = sli_nn_calc_offset_nhwc(height, width, depth, 0, x, y, ch);
        val = data[index];
        printf("0x%02X, ", val);
      }
      printf("\n");
    }
  }
#else
  // Print matrix data as laid out in memory
  for (int y = 0; y < height; y++) {
    printf("//   Y = %d,  X = 0..%d,  Channel = 0..%d ->\n", y, width - 1, depth - 1);
    for (int x = 0; x < width; x++) {
      for (int ch = 0; ch < depth; ch++) {
        int index = sli_nn_calc_offset_nhwc(height, width, depth, 0, x, y, ch);
        val = data[index];
        printf("0x%02X, ", val);
      }
      printf("\n");
    }
  }
#endif
}

/***************************************************************************//**
 * @brief Print the input matrix for a model operation.
 ******************************************************************************/
void harvest_input_matrix(int operation_index)
{
  const tflite::Operator *op = model->subgraphs()->Get(0)->operators()->Get(operation_index);
  int tensor_index = op->inputs()->Get(0);
  const TfLiteEvalTensor *tensor =
    sl_ml_model_profiler_interpreter()->GetEvalTensor(tensor_index);

  if ((tensor->type == kTfLiteInt8) && (tensor->dims->size == 4)) {
    const int8_t *in_data = tensor->data.int8;
    int height = tensor->dims->data[1];
    int width  = tensor->dims->data[2];
    int depth  = tensor->dims->data[3];
    printf("Input tensor dimensions: %dx%dx%dx%d\n", tensor->dims->data[0],
           height, width, depth);
    print_matrix_3d_u8(height, width, depth, reinterpret_cast<const uint8_t *>(in_data));
  }
}

/***************************************************************************//**
 * @brief Print the output matrix for a model operation.
 ******************************************************************************/
void harvest_output_matrix(int operation_index)
{
  const tflite::Operator *op = model->subgraphs()->Get(0)->operators()->Get(operation_index);
  int tensor_index = op->outputs()->Get(0);
  const TfLiteEvalTensor *tensor =
    sl_ml_model_profiler_interpreter()->GetEvalTensor(tensor_index);

  if ((tensor->type == kTfLiteInt8) && (tensor->dims->size == 4)) {
    const int8_t *out_data = tensor->data.int8;
    int height = tensor->dims->data[1];
    int width  = tensor->dims->data[2];
    int depth  = tensor->dims->data[3];
    printf("Output tensor dimensions: %dx%dx%dx%d\n", tensor->dims->data[0],
           height, width, depth);
    print_matrix_3d_u8(height, width, depth, reinterpret_cast<const uint8_t *>(out_data));
  }
}
#endif

// Subclass tflite::MicroProfiler to get Invoke() hooks from model layers.
class SlProfiler : public tflite::MicroProfilerInterface {
public:
  /***************************************************************************//**
   * @brief Construct an empty profiling session.
   ******************************************************************************/
  SlProfiler() : cpu_cycles(0), total_cpu_cycles_(0), total_mvp_instructions_(0), total_mvp_stall_cycles_(0), operation_index_(0),
    wall_tick_start_(0U), total_wall_ticks_(0U)
  {
  }

  /***************************************************************************//**
   * @brief Destroy the profiler.
   ******************************************************************************/
  ~SlProfiler() override = default;

  /***************************************************************************//**
   * @brief Clear all profiling session totals.
   ******************************************************************************/
  void reset_metrics()
  {
    cpu_cycles = 0;
    total_cpu_cycles_ = 0;
    total_mvp_instructions_ = 0;
    total_mvp_stall_cycles_ = 0;
    operation_index_ = 0;
    wall_tick_start_ = 0;
    total_wall_ticks_ = 0;
  }

  /***************************************************************************//**
   * @brief Start collecting metrics for one model operation.
   ******************************************************************************/
  uint32_t BeginEvent(const char *tag) override
  {
    printf("--------------------------------------------\n");
    printf("%d: %s\n", operation_index_, tag);
#if defined(SL_PRINT_MATRIX_DATA)
    harvest_input_matrix(operation_index_);
#endif

    sli_ml_mvp_perfcnt_reset_all();
    sli_ml_mvp_progcnt_reset();

    wall_tick_start_ = sl_sleeptimer_get_tick_count64();
    cpu_cycles = DWT->CYCCNT;
    return 0;
  }

  /***************************************************************************//**
   * @brief Stop collecting and print metrics for one model operation.
   ******************************************************************************/
  void EndEvent(uint32_t event_handle) override
  {
    // MVP Metrics
    uint32_t mvp_instructions;
    uint32_t mvp_stall_cycles;

    (void)event_handle;
    cpu_cycles = DWT->CYCCNT - cpu_cycles;
    total_cpu_cycles_ += cpu_cycles;
    {
      uint64_t wall_end = sl_sleeptimer_get_tick_count64();
      uint64_t wd = wall_end - wall_tick_start_;
      total_wall_ticks_ += wd;
      sli_print_wall_time_total("Execution time:   ", wd);
    }
    sli_print_ui32("CPU cycle count:   ", cpu_cycles, "\n");

    // MVP Metrics
    mvp_instructions = sli_ml_mvp_perfcnt_get(0);
    if (mvp_instructions > 0) {
      mvp_stall_cycles = sli_ml_mvp_perfcnt_get(1);

      total_mvp_instructions_ += mvp_instructions;
      total_mvp_stall_cycles_ += mvp_stall_cycles;

      sli_print_ui32("MVP instructions:  ", mvp_instructions, "\n");
      sli_print_ui32("MVP stall cycles:  ", mvp_stall_cycles, "\n");
    }

#if defined(SL_PRINT_MATRIX_DATA)
    harvest_output_matrix(operation_index_);
#endif
    operation_index_++;
  }

  /***************************************************************************//**
   * @brief Get total CPU cycles for the current profiling session.
   ******************************************************************************/
  uint32_t total_cpu_cycles(void)
  {
    return total_cpu_cycles_;
  }

  /***************************************************************************//**
   * @brief Get total MVP instructions for the current profiling session.
   ******************************************************************************/
  uint32_t total_mvp_instructions(void)
  {
    return total_mvp_instructions_;
  }

  /***************************************************************************//**
   * @brief Get total MVP stall cycles for the current profiling session.
   ******************************************************************************/
  uint32_t total_mvp_stall_cycles(void)
  {
    return total_mvp_stall_cycles_;
  }

  /***************************************************************************//**
   * @brief Get the current model operation index.
   ******************************************************************************/
  uint32_t operation_index(void)
  {
    return operation_index_;
  }

  /***************************************************************************//**
   * @brief Get total wall-clock ticks for the current profiling session.
   ******************************************************************************/
  uint64_t total_wall_ticks(void)
  {
    return total_wall_ticks_;
  }

private:
  uint32_t cpu_cycles;
  uint32_t total_cpu_cycles_;
  uint32_t total_mvp_instructions_;
  uint32_t total_mvp_stall_cycles_;
  int operation_index_;
  uint64_t wall_tick_start_;
  uint64_t total_wall_ticks_;
  TF_LITE_REMOVE_VIRTUAL_DELETE
};

SlProfiler profiler;
}  // namespace

/***************************************************************************//**
 * @brief Initialize the model and profiling hardware.
 ******************************************************************************/
bool model_profiler_init(void)
{
  printf("\n--------------------------------------------\n");
  printf("Model profiler.\n");

  sl_sleeptimer_init();

  const uint32_t cpu_freq = sl_ml_model_profiler_cpu_frequency();
  printf("CPU core frequency: %.1f MHz\n", (float)cpu_freq / 1000000.0);
  printf("Sleeptimer frequency: %lu Hz\n",
         (unsigned long)sl_sleeptimer_get_timer_frequency());

  // Load the model (flatbuffer + buffers from generated sl_ml_model_soc_model_profiler).
  printf("--------------------------------------------\n");
  printf("Loading model.\n");

  size_t arena_size = 0U;
  if (!sl_ml_model_profiler_load_model(nullptr, &profiler, &arena_size)) {
    printf("Could not load model!\n");
    return false;
  }

  model = sl_ml_model_profiler_model();
  if (model == nullptr) {
    printf("Model is unavailable.\n");
    return false;
  }
  if (model->version() != TFLITE_SCHEMA_VERSION) {
    printf("Model provided is schema version %" PRIu32 ", only version "
                                                       "%d is supported.",
           model->version(), TFLITE_SCHEMA_VERSION);
    return false;
  }
  // if (model->description() != nullptr) {
  //   const flatbuffers::String *desc = model->description();
  //   printf("%s\n", desc->c_str());
  // }
  sli_print_ui32("\nTFLM model tensor buffer total: ",
                 static_cast<uint32_t>(arena_size),
                 "\n");

  printf("\n--------------------------------------------\n");
  printf("Starting model profiler.\n");

  // Prepare DWT core cycle counting.
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  ENERGY_PROFILING_INIT();

  return true;
}

/***************************************************************************//**
 * @brief Run and profile model inference.
 ******************************************************************************/
void model_profiler_process_action(void)
{
  SLMicroInterpreter *active_interpreter =
    sl_ml_model_profiler_interpreter();
  if (active_interpreter == nullptr) {
    printf("Model interpreter is not initialized\n");
    return;
  }

  TfLiteTensor *input_tensor = active_interpreter->input(0);
  if (input_tensor == nullptr || input_tensor->data.data == nullptr) {
    printf("No input tensor\n");
    return;
  }

  bool invoke_ok = true;
  for (int i = 0; i < 2; ++i) {
    profiler.reset_metrics();
    memset(input_tensor->data.data, 0, input_tensor->bytes);

    if (!sl_ml_model_profiler_run_model()) {
      printf("Model invocation failed !\n");
      invoke_ok = false;
      break;
    }

    ENERGY_PROFILING_INFERENCE_DELAY();
  }

  if (!invoke_ok) {
    return;
  }

  printf("--------------------------------------------\n");
  printf("--------------------------------------------\n");
  printf("Profiling summary:\n");
  sli_print_wall_time_total("Total execution time (all ops): ", profiler.total_wall_ticks());
  sli_print_ui32("Total CPU cycle count:  ", profiler.total_cpu_cycles(), "\n");

  auto total_mvp_instructions = profiler.total_mvp_instructions();
  if (total_mvp_instructions > 0) {
    sli_print_ui32("Total MVP instructions: ", total_mvp_instructions, "\n");
    sli_print_ui32("Total MVP stall cycles: ", profiler.total_mvp_stall_cycles(), "\n");
  }
  printf("--------------------------------------------\n");
  printf("--------------------------------------------\n");

  printf("Model profiling done.\n");
}
