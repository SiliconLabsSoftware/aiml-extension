/***************************************************************************//**
 * @file
 * @brief Silicon Labs Feature Generation Initialization with image source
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
#ifndef SL_ML_IMAGE_FEATURE_GENERATION_H
#define SL_ML_IMAGE_FEATURE_GENERATION_H

#include "sl_status.h"
#include "sl_component_catalog.h"
#include "sl_ml_parameter_types.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "tensorflow/lite/c/common.h"

#ifdef __cplusplus
extern "C" {
#endif

/***************************************************************************//**
 * @defgroup ml_image_feature_generation Image Feature Generator
 * @brief Processes camera images and extracts features for machine learning
 *        image classification applications.
 *
 * The image feature generator process input image captured from camera 
 * and extracts required features to use with machine learning image classification
 * applications using a camera as an image source.
 *
 * @details
 * ## Feature Generation

 * The captured image is pre-processed (crop, mean/std) using @c parameters.* from
 * the model @c .mlconf, exposed as @ref sl_fe_video_config_t at build time.
 *
 *                 Image
 *                   │
 *           ┌───────▼───────┐
 *           │      Crop     │
 *           └───────┬───────┘
 *                   │
 *           ┌───────▼───────┐
 *           │  Check mean   │
 *           └───────┬───────┘
 *                   │
 *           ┌───────▼───────┐
 *           │ Normalization │
 *           └───────┬───────┘
 *                   │
 *                   ▼
 *                 Model
 *
 * ##  Usage
 * sl_ml_image_feature_generation_init() initializes feature generation from
 * @ref sl_fe_video_config_t (for example @c sl_fe_cam_primary_video_config in
 * auto-generated @c sl_ml_<model>_config.h from @c .mlconf). It also
 * initializes and starts the camera in streaming mode, which places the image
 * samples into a ping-pong-buffer.
 *
 * The image is pre-processed and filled in input tensor when
 * sl_ml_image_feature_generation_fill_tensor() is called.
 *
 * To retrieve the generated features
 * sl_ml_image_feature_generation_fill_tensor() must be called.
 *
 *
 * ### Example
 *
 * When used with TensorFlow Lite Micro, the image feature generator can be used to fill
 * a tensor directly by using sl_ml_image_feature_generation_fill_tensor(). However,
 * the model has to be trained using the same feature generator configurations as
 * used for inference, configured in the same @ref sl_fe_video_config_t.
 *
 * ```
 * #include "sl_tflite_micro_init.h"
 * #include "sl_ml_image_feature_generation.h"
 *
 * void main(void)
 * {
 *   sl_ml_image_feature_generation_init(&sl_fe_cam_primary_video_config);
 *
 *   while(1){ *
 *     if(do_inference){
 *       sl_ml_image_feature_generation_fill_tensor(sl_tflite_micro_get_input_tensor());
 *       sl_tflite_micro_get_interpreter()->Invoke();
 *     }
 *
 *     ...
 *
 *   }
 * }
 *
 * ```
 * @{
 ******************************************************************************/

/***************************************************************************//**
 * @brief
 *    Initialize the video frontend from @p config (no camera).
 *
 * @details
 *    Stores runtime parameters, validates resolution, allocates capture and crop
 *    buffers, and initializes the crop LUT when enabled. Safe to call again;
 *    releases any prior buffers (and stops the camera if it was running).
 *    Supports @c color_space RGB or GRAY, 1 or 3 @c camera_image_channels and
 *    @c resize_type CROP; the model input must fit inside the camera image.
 *    @c manual_config_enable has no effect.
 *
 * @param[in] config
 *    Video frontend configuration from generated model metadata.
 *
 * @return
 *    SL_STATUS_OK on success, SL_STATUS_INVALID_PARAMETER for invalid sizes or
 *    type, SL_STATUS_NOT_SUPPORTED for unsupported color space, channels or
 *    resize type.
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_frontend_init(const sl_fe_video_config_t *config);

/***************************************************************************//**
 * @brief
 *    Set up the camera as an image source for feature generation.
 *
 * @details
 *    Calls @ref sl_ml_image_feature_generation_frontend_init, starts the camera,
 *    and registers the optional JLink "image" stream.
 *
 * @param[in] config
 *    Video frontend from @c .mlconf (@c sl_fe_cam_primary_video_config in
 *    @c sl_ml_<model>_config.h).
 *
 * @return
 *    SL_STATUS_OK if @ref sl_ml_initialize_arducam_camera succeeded. JLink
 *    "image" stream registration is optional: on failure, a warning is printed
 *    to the log and the function still returns SL_STATUS_OK; @ref sl_ml_dump_image
 *    and PC-side visualization are inactive until a future successful registration.
 *    SL_STATUS_NULL_POINTER if @p config is NULL. If frontend or camera init
 *    failed, that status (e.g. SL_STATUS_INVALID_PARAMETER, SL_STATUS_BUS_ERROR);
 *    @ref sl_ml_image_feature_generation_reset was run before return.
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_init(const sl_fe_video_config_t *config);

/***************************************************************************//**
 * @brief
 *    Fill a TensorFlow tensor with feature data.
 *    Data type of input image for model will be selected based on model configuration.
 *
 * @param[in] input_tensor
 *    The input tensor to fill with features.
 *
 * @note
 *    This function overwrites the entire input tensor.
 *
 * @return
 *    SL_STATUS_OK for success
 *    SL_STATUS_INVALID_PARAMETER Tensor type or size does not correspond with
 *    configuration
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_fill_tensor(TfLiteTensor* input_tensor);

/***************************************************************************//**
 * @brief
 *    Set up the aurducam as an image source for feature generation and
 *    initialize the camera with configuration.
 *
 * @return
 *    SL_STATUS_OK for success
 *    SL_STATUS_FAIL
 ******************************************************************************/
sl_status_t sl_ml_initialize_arducam_camera();

/***************************************************************************//**
 * @brief
 *    Set up the JLink stream as output node. Image data streamed over JLink
 *    to python interface.
 *
 * @return
 *    SL_STATUS_OK for success
 *    SL_STATUS_FAIL
 ******************************************************************************/
void sl_ml_dump_image(const uint8_t* image_data, uint32_t image_length);

/***************************************************************************//**
 * @brief
 *    Retrieve image from ping-pog buffer captured from aurducam.
 *    Store image data to destination pointer.
 *
 ******************************************************************************/
void sl_ml_retrieve_next_camera_image(uint8_t** image_data, uint32_t *image_size);

/***************************************************************************//**
 * @brief
 *    Initializes Look up table for croping image.
 *
 ******************************************************************************/
void sl_ml_image_crop_lut_init();

/***************************************************************************//**
 * @brief
 *    Retrieve the features, scales them by the given scaler, and fills float buffer.
 *
 *    buffer = (float)image_data * scaler

 * @param[out] buffer
 *    Pointer to the buffer to store the scaled feature data
 *
 * @param[in] num_elements
 *    The number of elements corresponding to the size of the buffer; If this is
 *    not large enough to store the entire feature buffer the function will return
 *    with an error.
 *
 * @param[in] scaler
 *    The scaling factor to apply to each feature value.
 *
 * @note
 *    This function overwrites the entire buffer.
 *
 * @return
 *    SL_STATUS_OK for success
 *    SL_STATUS_INVALID_PARAMETER num_elements too small
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_get_image_scaled(uint8_t* image_data, float *buffer, size_t num_elements, float scaler);

/***************************************************************************//**
 * @brief
 *    Computes mean and mean square of input image.
 *
 *    mean = ((float)image_data / (width*length)
 *
 * @param[out] mean
 *    Pointer to the running mean; reset to 0 at entry, then set to the sample mean.
 *
 * @param[out] mean2
 *    Pointer to the Welford M2 accumulator; reset to 0 at entry, then set so that
 *    population variance is mean2 / num_elements.
 *
 * @param[in] num_elements
 *    The number of elements corresponding to the size of the buffer; If this is
 *    not large enough to store the entire feature buffer the function will return
 *    with an error.
 *
 * @return
 *    SL_STATUS_OK for success
 *    SL_STATUS_INVALID_PARAMETER num_elements too small
 ******************************************************************************/
sl_status_t sl_ml_get_image_mean(uint8_t *in_cam_image, float *mean, float *mean2, size_t num_elements);

/***************************************************************************//**
 * @brief
 *    Retrieve the features, normalizes them by centering about their mean and standard deviation
 *    and fills float buffer.
 *
 *    buffer = ((float)image_data - mean(image_data)) / std(image_data)

 * @param[out] buffer
 *    Pointer to the buffer to store the normalized feature data
 *
 * @param[in] mean
 *    float mean, mean value of image.
 *
 * @param[in] mean2
 *    Welford M2 from @ref sl_ml_get_image_mean; population variance is mean2 / num_elements.
 *
 * @param[in] num_elements
 *    The number of elements corresponding to the size of the buffer; If this is
 *    not large enough to store the entire feature buffer the function will return
 *    with an error.
 *
 * @note
 *    This function overwrites the entire buffer.
 *    std uses population variance: sqrtf(mean2 / num_elements). A small floor is applied
 *    to the divisor so uniform or near-uniform crops (std ~ 0) do not produce Inf/NaN; negative
 *    variance from float error is clamped to zero before sqrtf.
 *
 * @return
 *    SL_STATUS_OK for success
 *    SL_STATUS_INVALID_PARAMETER num_elements too small
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_get_image_mean_std_normalized(uint8_t* image_data, float *buffer,float mean, float mean2, size_t num_elements);

/***************************************************************************//**
 * @brief
 *    Retrieve the features quantized to signed integer numbers in the range
 *    -128 to 127 (int8) and copy them to the provided buffer.
 *
 *    @ref range_min and @ref range_max set the valid range of which values are
 *    quantized from.
 *
 * @param[out] buffer
 *    Pointer to the buffer to store the feature data
 *
 * @param[in] num_elements
 *    The number of elements corresponding to the size of the buffer, if this is
 *    not large enough to store the entire feature buffer the function will return
 *    with an error.
 *
 * @param[in] range_min
 *    Determines the lower point of the range to quantize features from
 *
 * @param[in] range_max
 *    Determines the largest point of the range to quantize features from
 *
 * @note
 *    This function overwrites the entire buffer.
 *
 * @return
 *    SL_STATUS_OK for success
 *    SL_STATUS_INVALID_PARAMETER invalid input parameters
 ******************************************************************************/
sl_status_t sli_ml_image_feature_generation_get_image_quantized(uint8_t* image_data, int8_t *buffer,
                                                                size_t num_elements);

/***************************************************************************//**
 * @brief
 *    Retrieve the features as type float32 and copy them to the provided buffer.
 *
 * @param[out] buffer
 *    Pointer to the buffer to store the feature data
 *
 * @param[in] num_elements
 *    The number of elements corresponding to the size of the buffer; If this is
 *    not large enough to store the entire feature buffer the function will return
 *    with an error.
 *
 * @note
 *    This function overwrites the entire buffer.
 *
 * @return
 *    SL_STATUS_OK for success
 *    SL_STATUS_INVALID_PARAMETER num_elements too small
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_get_image_raw_float32(uint8_t* image_data, float *buffer, size_t num_elements);

/***************************************************************************//**
 * @brief
 *    Reset the state of the image feature generator.
 ******************************************************************************/
void sl_ml_image_feature_generation_reset();

/***************************************************************************//**
 * @brief
 *  Function to convert image color space to gray.
 *
 * @param[out] img
 *  Pointer holding reference to image data.
 ******************************************************************************/
void sl_ml_convert_rgb565_to_gray(uint8_t* img);

/** @} (end addtogroup ml_image_feature_generation) */

#ifdef __cplusplus
}
#endif

#endif // SL_ML_IMAGE_FEATURE_GENERATION_H
