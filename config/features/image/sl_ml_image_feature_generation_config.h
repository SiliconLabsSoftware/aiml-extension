/***************************************************************************//**
 * @file
 * @brief Image feature generation configuration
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

#ifndef SL_ML_IMAGE_FEATURE_GENERATION_CONFIG_H
#define SL_ML_IMAGE_FEATURE_GENERATION_CONFIG_H

#pragma message("sl_ml_image_feature_generation_config.h is deprecated. \
Do not include this header in new code; it is kept only so upgraded applications still build and will be removed in a future release. \
Use sl_fe_video_config_t from the auto-generated sl_ml_<model>_config.h (e.g. sl_fe_cam_primary_video_config) and sl_ml_image_feature_generation_init().")

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/***************************************************************************//**
 * @deprecated Remove calls to this function; use @c sl_fe_video_config_t from the
 *             auto-generated @c sl_ml_<model>_config.h and call
 *             @c sl_ml_image_feature_generation_init().
 ******************************************************************************/
__attribute__((deprecated("Remove calls to sl_ml_image_feature_generation_load_model_settings(); use sl_fe_video_config_t from the auto-generated sl_ml_<model>_config.h (e.g. sl_fe_cam_primary_video_config) and call sl_ml_image_feature_generation_init().")))
static inline bool sl_ml_image_feature_generation_load_model_settings(const void *tflite_flatbuffer)
{
  (void)tflite_flatbuffer;
  return true;
}

#ifdef __cplusplus
}
#endif

#include "sl_status.h"
#include "sl_ml_parameter_types.h"
#include "sl_ml_image_feature_generation.h"

/***************************************************************************//**
 * @brief
 *    Fixed default video frontend for upgraded applications only.
 *
 * @details
 *    New code should use @c sl_fe_video_config_t from auto-generated
 *    @c sl_ml_<model>_config.h.
 ******************************************************************************/
static inline const sl_fe_video_config_t *sl_fe_video_get_default_config(void)
{
  static const sl_fe_video_config_t sli_default_video_config = {
    .type = SL_ML_PARAMETER_TYPE_VIDEO,
    .camera_image_width = 160,
    .camera_image_height = 120,
    .camera_image_channels = 3,
    .color_space = SL_ML_COLOR_SPACE_RGB,
    .resize_type = SL_ML_RESIZE_TYPE_CROP,
    .model_input_width = 160,
    .model_input_height = 120,
    .manual_config_enable = false,
    .samplewise_norm_rescale = 0.0f,
    .samplewise_norm_mean_and_std = 0,
    .crop_use_lut = true,
    .buffer_count = 2,
    .mean_threshold = 0,
  };
  return &sli_default_video_config;
}

#ifndef __cplusplus
__attribute__((deprecated("Use sl_ml_image_feature_generation_init(&sl_fe_cam_primary_video_config from sl_ml_<model>_config.h) instead; the no-argument form loads built-in defaults from the deprecated config header.")))
static inline sl_status_t sli_ml_image_feature_generation_init_default(void)
{
  return sl_ml_image_feature_generation_init(sl_fe_video_get_default_config());
}

#define sl_ml_image_feature_generation_init() \
  sli_ml_image_feature_generation_init_default()
#else
/***************************************************************************//**
 * @deprecated Use sl_ml_image_feature_generation_init(&sl_fe_cam_primary_video_config) instead.
 ******************************************************************************/
[[deprecated("Use sl_ml_image_feature_generation_init(&sl_fe_cam_primary_video_config from sl_ml_<model>_config.h) instead; this overload loads built-in defaults from the deprecated config header.")]]
inline sl_status_t sl_ml_image_feature_generation_init(void)
{
  return sl_ml_image_feature_generation_init(sl_fe_video_get_default_config());
}
#endif

#endif // SL_ML_IMAGE_FEATURE_GENERATION_CONFIG_H
