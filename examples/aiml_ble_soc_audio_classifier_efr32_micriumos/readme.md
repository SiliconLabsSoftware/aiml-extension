# BLE Audio Classifier

This application uses TensorFlow Lite for Microcontrollers to run audio
classification machine learning models to classify words from audio data
recorded from a microphone. The detection is visualized using the LEDs on the
board and the classification results are written to the VCOM serial port.
Additionally, the classification results are transmitted to a connected
Bluetooth Low Energy (BLE) client.

__NOTE:__ This application targets the [BRD2601](https://www.silabs.com/development-tools/wireless/efr32xg24-dev-kit) embedded platform.

## Prerequisites

This application requires the Simplicity SDK Bluetooth components
(`bluetooth_stack`, `gatt_configuration`, etc.). Generate the project with
Simplicity Studio or `slc generate` after installing dependencies via
`slt install`. If Bluetooth components are not present in your SDK framework,
add the Bluetooth SDK extension to your environment before generating.

## Pac-Man Demo

A webpage demo is available to work with this application
(<https://github.com/SiliconLabsSoftware/aiml-pacman-webapp>). The webpage connects to the development board via
Bluetooth Low Energy (BLE). Once connected, the application uses machine learning
to detect the keywords:

- left
- right
- up
- down
- stop
- go

When a keyword is detected, the result is sent to the webpage via BLE, which
then moves Pac-Man on the webpage accordingly.

The firmware is independent of this demo.

## Behavior

Upon startup, the application begins advertising via Bluetooth Low Energy (BLE)
with:

- __Device Name:__ `BLE_AIML_KWS`
- __Service UUID:__ `c20ffe90-4ed4-46b9-8f6c-ec143fce3e4e`

The service has one characteristic with the properties `Read` and `Notify`.
The contents of this characteristic is a string with the format:

```
<detect-class-id>,<confidence>
```

Where:

- __detect class id__ - Is the class ID of the detected keyword
- __confidence__ - Is the probability score of the detected keyword as a uint8 (i.e. 255 = highest confidence)

The BLE client is notified whenever a keyword is detected.

__NOTE:__ Keyword detection is only active when a BLE client is connected.

The application uses two LEDs to show detection and activity and prints
detection results and debug log output on the VCOM serial port. In the
application configuration file called `config/audio_classifier_config.h` the user
can select which LED to use for activity and which LED to use for detection. By
default the detection LED is green/led1 and the activity LED is red/led0.

At a regular interval the application performs an inference and the result
is processed to find the average score for each class in the current window.
If the top result score is higher than a detection threshold then a detection
is triggered and the detection LED (green) will light up for about 750 ms.

Once the detection LED turns off the application goes back to responding to the
input data. If the change in model output is greater than a configurable
sensitivity threshold, then the activity LED (red) will blink for about 500 ms.

The activity LED indicates that audio has been detected on the input and the
model output is changing, but no clear classification was made.

In audio classification, it is common to have some results that map to silence or
unknown. These results are something that we usually want to ignore. This is
being filtered out in the audio classifier application based on the label text.
By default, any labels that start with an underscore are ignored when processing
results. This behavior can be disabled in the application configuration file.

## Model

The application uses the `keyword_spotting_pacman_v3.tflite` model by default.
It detects six keywords:

- left
- right
- up
- down
- stop
- go

The model also outputs an `_unknown_` background class. Labels that start with
an underscore are ignored during keyword detection.

The application is designed to work with an audio classification model compiled
for the EdgeML SDK. To use a different model, replace the `.tflite` file in the
`tflite_models/tflite` folder, update the corresponding `ml_model` and `fe_audio`
component instances in the `.slcp` file, and provide a matching compiler
configuration under `config/compiler/`. The component instance names do not
need to match the model file name.

For inference to work correctly, the audio feature generator must use the same
configuration as the model was trained with. Model parameters such as class
labels, detection thresholds, and timing settings are embedded in the metadata
section of the `.tflite` file. This application reads those parameters at startup
to configure recognition and the audio feature generator automatically.

## References

- [EdgeML SDK documentation](https://docs.silabs.com/machine-learning/latest/aiml-developing-with)
- [Bluetooth Documentation](https://docs.silabs.com/bluetooth/latest/)
- [TensorFlow Lite Micro](https://www.tensorflow.org/lite/microcontrollers)
