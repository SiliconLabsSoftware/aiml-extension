# ML Data Capture

This application collects raw motion data from an IMU sensor—including accelerometer, gyroscope, and orientation readings—and logs the data to a CSV file using the host tool `sml-capture-data`. It is designed for gesture recognition, motion tracking, and building datasets for machine learning applications.

## Behavior

- The IMU sensor is sampled at **100 Hz**.
- Each sample includes:
  - **Accelerometer**: x, y, z (m/s² or g)
  - **Gyroscope**: x, y, z (°/s or rad/s)
  - **Orientation**: pitch, roll, yaw (degrees or radians)
- Data is streamed to the serial port in real time.
- Install and run `sml-capture-data` on the host to read the J-Link IMU stream and write CSV.
  This tool now ships from a separate package called `silabs-ml`, also known as
  Simplicity Machine Learning Tools:

```console
sml-capture-data --target-freq 100 --save --out-dir ./csv
```

Requires Simplicity Commander (or the J-Link pack) on `PATH` so the tool can load the native J-Link library.

## Usage

1. Flash the firmware to the board.
2. Connect the board via USB and open the serial port.
3. Run `sml-capture-data` to begin logging data to a CSV file.
4. Perform gestures or movements while data is being collected.

## Notes

- No machine learning inference is performed on-device.
- This setup is intended for **data collection only**.
- Ensure consistent movement patterns and sampling conditions for cleaner datasets.
- The collected data can later be used to train models for gesture recognition, activity classification, or motion analysis.
