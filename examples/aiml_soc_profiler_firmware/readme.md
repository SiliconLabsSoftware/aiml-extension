# ML Profiler Firmware

This application uses TensorFlow Lite for Microcontrollers and the
`ml_profiler` component to profile machine-learning models. It supports EFR32,
SiWG301 targets.

## Default behavior

The profiler firmware includes a default model. After the profiler firmware is
flashed, the application loads that model automatically and writes the profiling
results to VCOM. No separate model conversion or application build is required
to run the default model.

The output is organized as follows:

- **Session information** identifies the board, OPN, processor, total flash and
  RAM, tensor-arena size, and accelerator.
- **Counters** report CPU frequency and the profiler's current memory usage.
- **Events** report one model operator at a time. Each event includes the input
  and output tensor shapes, CPU cycles, execution time, CPU utilization, and
  accelerator metrics when the target provides an accelerator.

SiWG301 uses the Cortex-M33 CPU and CMSIS-NN; therefore its MVP cycle
and stall counts are zero.

## VCOM outcomes

VCOM provides these outcomes after the profiler starts:

- The session output confirms the board, device, processor, available memory,
  tensor-arena allocation, and selected accelerator.
- The counter output shows the processor frequency and profiler memory usage.
- Each operator event identifies the operator and its input/output tensor
  shapes.
- Each completed event reports CPU cycles, execution time, CPU utilization,
  clock rate, MACs per cycle, and accelerator cycles/stalls when applicable.
- The final output lets you identify the operators that contribute most to the
  model's inference time.

