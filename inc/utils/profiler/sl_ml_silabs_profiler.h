/***************************************************************************/ /**
 * @file sl_ml_silabs_profiler.h
 * @brief TFLM `MicroProfilerInterface` implementation for Silicon Labs model profiling.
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
#ifndef SL_ML_SILABS_PROFILER_H
#define SL_ML_SILABS_PROFILER_H

#include <stdbool.h>
#include <stdio.h>
#include <cstdint>
#include <stdint.h>
#include <memory>
#include "sl_ml_profiler_config.h"
#include "sl_ml_profiler_interpreter.h"
#include "sl_ml_profiler_debug_channel.h"

#include "sl_sleeptimer.h"

#if defined(SL_COMPONENT_CATALOG_PRESENT)
    #include "sl_component_catalog.h"
#endif

namespace sl {
namespace ml {

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */

	// Subclass tflite::MicroProfiler to get Invoke() hooks from model layers.
	class SilabsProfiler : public tflite::MicroProfilerInterface {
	public:
		/***************************************************************************//**
		 * @brief
		 *    Default constructor.
		 *
		 * @details
		 *    Initializes internal counters. Does not create an interpreter or
		 *    allocate any tensor arena.
		 ******************************************************************************/
		SilabsProfiler();

		/***************************************************************************//**
		 * @brief
		 *    Destructor.
		 ******************************************************************************/
		~SilabsProfiler() override;

		/***************************************************************************//**
		 * @brief
		 *    Called by the MicroInterpreter at the start of an operator (profiler hook).
		 *
		 * @param[in] tag
		 *    Human-readable operator name from the interpreter.
		 *
		 * @return
		 *    Event handle (always 0; reserved for future use).
		 ******************************************************************************/
		uint32_t BeginEvent(const char* tag) override;

		/***************************************************************************//**
		 * @brief
		 *    Called by the MicroInterpreter at the end of an operator (profiler hook).
		 *
		 * @param[in] event_handle
		 *    Handle returned from @ref BeginEvent (ignored).
		 ******************************************************************************/
		void EndEvent(uint32_t event_handle) override;

		/** Wired `SLMicroInterpreter` used to read eval tensors during profiling. */
		SLMicroInterpreter* interpreter_profiler = nullptr;
		/** Flatbuffer model pointer matching the active interpreter. */
		const tflite::Model* model_profiler = nullptr;

		/** Per-operator metrics written by @c BeginEvent / @c EndEvent.
		 *  Read-only from outside the profiler; written during profiling. */
		sl_ml_profiler_event_info_t event_info;

		/** Session-level accumulated metrics (total MACs, cycles, etc.).
		 *  Populated incrementally; @c total_num_macs is valid after each
		 *  complete inference pass. */
		sl_ml_profiler_end_session_info_t end_session_info;

	protected:
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `CONV_2D` from flatbuffer tensor shapes.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_conv2d(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `FULLY_CONNECTED`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_fc(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `TRANSPOSE_CONV`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_tconv(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `DEPTHWISE_CONV_2D`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_dwconv(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `MAX_POOL_2D`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_maxpool(const tflite::Operator* op);

		/***************************************************************************//**
		 * @brief
		 *    Resolve eval tensor by id from the wired `SLMicroInterpreter`.
		 *
		 * @param[in] tensor_id
		 *    Zero-based eval tensor index.
		 *
		 * @return
		 *    Pointer to the eval tensor, or `nullptr` when unavailable.
		 ******************************************************************************/
		virtual const TfLiteEvalTensor* sli_ml_profiler_eval_tensor(int tensor_id) const;

	private:

		//uint32_t cpu_freq;
		uint32_t cpu_freq_ = 0;
		uint32_t operation_index_;

		// Model specific values
		uint32_t number_of_inferences_;
		uint16_t number_operators_model_;
		uint16_t operator_num_in_model_;
		const char *op_name_;

		sl_ml_profiler_start_session_info_t start_session_info;
#if (SL_ML_ENABLE_PROFILER_DEBUG_MSG)
		sl_ml_profiler_counter_pkt_info_t counter_pkt_info;
#endif //SL_ML_ENABLE_PROFILER_DEBUG_MSG

		// counter metrics
		uint32_t cpu_cnt_start = 0;
		uint64_t wall_tick_start_ = 0;
		uint32_t wall_ticks_delta_ = 0; /* per-op delta for cpu_util */
		uint32_t mvp_instructions=0;
		uint32_t mvp_stall_cycles=0;
		// flag to indicate kernel use from MVP
		bool mvp_counter_enabled = false;

		// ================ SESSION METRICS FUNCTIONS =====================
		/***************************************************************************//**
		 * @brief Reset per-operator metrics and session counters for the next sample.
		 ******************************************************************************/
		bool sli_ml_profiler_metrics_reset();
		/***************************************************************************//**
		 * @brief Map CPUID to a Cortex-M core name string.
		 ******************************************************************************/
		const char* sli_ml_profiler_core_name();
		/***************************************************************************//**
		 * @brief MCU id from CMSIS `__CORTEX_M`, or invalid if unknown.
		 ******************************************************************************/
		sl_ml_mcu_id_t sli_ml_profiler_mcu_id();
		/***************************************************************************//**
		 * @brief Accelerator id (for example MVPv1) for session metadata.
		 ******************************************************************************/
		sl_ml_accelerator_id_t sli_ml_profiler_accel_id();
		/***************************************************************************//**
		 * @brief
		 *    Build the start-session packet fields (board, MCU, arena, model).
		 *
		 * @param[out] info
		 *    Start-session structure to fill; must not be NULL.
		 ******************************************************************************/
		void sli_ml_profiler_session_start_fill(sl_ml_profiler_start_session_info_t* info);
		/***************************************************************************//**
		 * @brief Accumulate end-of-operator stats and finalize the session when done.
		 ******************************************************************************/
		void sli_ml_profiler_session_end_fill();
		// ================ COUNTER FUNCTIONS =====================
		/***************************************************************************//**
		 * @brief Measure `.data` segment size from the linker memory map.
		 *
		 * @return Initialized data size in bytes.
		 ******************************************************************************/
		size_t sli_ml_profiler_data_bytes();
		/***************************************************************************//**
		 * @brief Measure `.bss` segment size from the linker memory map.
		 *
		 * @return Zero-initialized data size in bytes.
		 ******************************************************************************/
		size_t sli_ml_profiler_bss_bytes();
		/***************************************************************************//**
		 * @brief Measure current stack depth below the linker stack top.
		 *
		 * @return Stack usage in bytes, or 0 if MSP is at or above the stack top.
		 ******************************************************************************/
		size_t sli_ml_profiler_stack_bytes();
		/***************************************************************************//**
		 * @brief Sum of data, bss, heap, and stack usage in KiB.
		 ******************************************************************************/
		float sli_ml_profiler_mem_kb(void);
		/***************************************************************************//**
		 * @brief
		 *    Rough active current model (A) from @p cpu_hz for energy estimates.
		 *
		 * @param[in] cpu_hz
		 *    CPU core clock frequency in hertz.
		 *
		 * @return
		 *    Estimated active current in amperes.
		 ******************************************************************************/
		float sli_ml_profiler_active_current_a(std::uint32_t cpu_hz);
#ifdef SL_ML_ENABLE_ENERGY_PROFILING
		/***************************************************************************//**
		 * @brief
		 *    Convert a CPU cycle delta to joules using @ref sli_ml_profiler_active_current_a.
		 *
		 * @param[in] delta_cycles
		 *    Elapsed core cycles for the interval being estimated.
		 *
		 * @return
		 *    Estimated energy in joules.
		 ******************************************************************************/
		float sli_ml_profiler_energy_j(uint32_t delta_cycles);
#endif // SL_ML_ENABLE_ENERGY_PROFILING
		// ================ EVENT METRIC FUNCTIONS =====================
		/***************************************************************************//**
		 * @brief Enable DWT cycle counter when the core supports it.
		 ******************************************************************************/
		void sli_ml_profiler_dwt_enable(void);
		/***************************************************************************//**
		 * @brief Read DWT `CYCCNT` (or 0 when unavailable).
		 ******************************************************************************/
		uint32_t sli_ml_profiler_cpu_cycles();
		/***************************************************************************//**
		 * @brief Snapshot CPU, wall, and MVP counters at operator start.
		 ******************************************************************************/
		void sli_ml_profiler_evt_cnt_begin();
		/***************************************************************************//**
		 * @brief Compute per-operator deltas and fill `event_info` at operator end.
		 ******************************************************************************/
		void sli_ml_profiler_evt_cnt_end();
		// ================ MODEL OP METRIC FUNCTIONS =====================
		/***************************************************************************//**
		 * @brief Dispatch MAC/op estimators from the current flatbuffer operator opcode.
		 ******************************************************************************/
		bool sli_ml_profiler_evt_start_fill();
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `AVERAGE_POOL_2D`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_avgpool(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `SOFTMAX`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_softmax(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `ADD`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_add(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `QUANTIZE`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_quantize(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `DEQUANTIZE`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_dequant(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `PAD`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_pad(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `RESHAPE` (shape copy only).
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_reshape(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `MEAN`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_mean(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `RESIZE_NEAREST_NEIGHBOR`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_resize_nn(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `RELU` / `RELU6`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_relu(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Estimate MACs/ops for `MUL`.
		 *
		 * @param[in] op
		 *    Current flatbuffer operator node.
		 ******************************************************************************/
		void sli_ml_profiler_op_mul(const tflite::Operator* op);
		/***************************************************************************//**
		 * @brief
		 *    Add scalar op count for fused activation on @p count elements.
		 *
		 * @param[in] activation
		 *    TFLite fused activation type.
		 * @param[in] count
		 *    Number of tensor elements affected.
		 *
		 * @return
		 *    Estimated extra scalar ops for the activation.
		 ******************************************************************************/
		uint32_t sli_ml_profiler_act_ops(tflite::ActivationFunctionType activation, int count);

		/***************************************************************************//**
		 * @brief
		 *    Copy up to four dims from eval tensor @p t into `layer_dimension_t`.
		 *
		 * @param[in] t
		 *    Source eval tensor; may be NULL.
		 * @param[out] dst
		 *    Destination shape structure; must not be NULL.
		 ******************************************************************************/
		void sli_ml_profiler_layer_dims(const TfLiteEvalTensor* t, layer_dimension_t* dst);

		/***************************************************************************//**
		 * @brief
		 *    Store shapes and MAC/op totals into `event_info` for the current op.
		 *
		 * @param[in] in
		 *    Input eval tensor for shape capture; may be NULL.
		 * @param[in] out
		 *    Output eval tensor for shape capture; may be NULL.
		 * @param[in] macs
		 *    Estimated multiply-accumulate count for the operator.
		 * @param[in] ops
		 *    Estimated scalar operation count for the operator.
		 ******************************************************************************/
		void sli_ml_profiler_note_op(const TfLiteEvalTensor* in,
		                           const TfLiteEvalTensor* out,
		                           uint64_t macs,
		                           uint64_t ops);
		// =============== OUTPUT FUNCTIONS =================================
		/***************************************************************************//**
		 * @brief Emit parent tracks for cores and counter groups (debug channel).
		 ******************************************************************************/
		void sli_ml_profiler_emit_parent_tracks();
		/***************************************************************************//**
		 * @brief Emit start-track packets for each processor core.
		 ******************************************************************************/
		void sli_ml_profiler_emit_core_tracks_start();
		/***************************************************************************//**
		 * @brief Emit end-track packets for processor cores at session end.
		 ******************************************************************************/
		void sli_ml_profiler_emit_core_tracks_end();
		/***************************************************************************//**
		 * @brief Emit start-track packets for counter streams (MHz, RAM, energy).
		 ******************************************************************************/
		void sli_ml_profiler_emit_cnt_tracks_start();
		/***************************************************************************//**
		 * @brief Emit end-track packets for counter streams at session end.
		 ******************************************************************************/
		void sli_ml_profiler_emit_cnt_tracks_end();
		/***************************************************************************//**
		 * @brief Fill and send start-session packet once per profiling session.
		 ******************************************************************************/
		void sli_ml_profiler_emit_session_start();
		/***************************************************************************//**
		 * @brief Fill and send end-session summary when the sample batch completes.
		 ******************************************************************************/
		void sli_ml_profiler_emit_session_end();
		/***************************************************************************//**
		 * @brief Emit instantaneous counter samples (CPU freq, RAM, energy).
		 ******************************************************************************/
		void sli_ml_profiler_emit_counter();
		/***************************************************************************//**
		 * @brief Emit start-event packet for the operator currently executing.
		 ******************************************************************************/
		void sli_ml_profiler_emit_event_start();
		/***************************************************************************//**
		 * @brief Emit end-event packet with measured cycles and MACs for the operator.
		 ******************************************************************************/
		void sli_ml_profiler_emit_event_end();
		/***************************************************************************//**
		 * @brief
		 *    Print @p n with thousands separators (console fallback formatting).
		 *
		 * @param[in] n
		 *    Unsigned 32-bit value to format.
		 ******************************************************************************/
		void sli_ml_profiler_print_u32_ts(uint32_t n);

		/***************************************************************************//**
		 * @brief
		 *    Print @p n with optional leading and trailing text.
		 *
		 * @param[in] lead_str
		 *    Text printed before the formatted number; may be NULL.
		 * @param[in] n
		 *    Unsigned 32-bit value to format.
		 * @param[in] lag_str
		 *    Text printed after the formatted number; may be NULL.
		 ******************************************************************************/
		void sli_ml_profiler_print_u32(const char* lead_str, uint32_t n, const char* lag_str);

		/***************************************************************************//**
		 * @brief
		 *    Convert sleeptimer tick delta to human-readable time and print it.
		 *
		 * @param[in] str
		 *    Label printed before the duration.
		 * @param[in] wall_ticks
		 *    Elapsed time in sleeptimer ticks.
		 ******************************************************************************/
		void sli_ml_profiler_print_time(const char* str, uint32_t wall_ticks);

	};

/** @endcond */

}  // namespace ml
}  // namespace sl

extern "C" {

}

#endif  // SL_ML_SILABS_PROFILER_H
