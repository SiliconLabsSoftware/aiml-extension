// Shared ML parameter / frontend / postprocessing types for generated sl_ml_*_config.h
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
  SL_ML_COLOR_SPACE_RGB = 0,
  SL_ML_COLOR_SPACE_BGR,
  SL_ML_COLOR_SPACE_HSV,
  SL_ML_COLOR_SPACE_GRAY,
} sl_color_space_t;

typedef enum {
  SL_ML_RESIZE_TYPE_CROP = 0,
  SL_ML_RESIZE_TYPE_SHRINK,
} sl_resize_type_t;

typedef enum {
  SL_ML_BOX_FORMAT_XYXY = 0,
  SL_ML_BOX_FORMAT_XYWH,
  SL_ML_BOX_FORMAT_YXYX,
} sl_bbox_format_t;

typedef enum {
  SL_ML_PARAMETER_TYPE_AUDIO = 0,
  SL_ML_PARAMETER_TYPE_VIDEO,
  SL_ML_PARAMETER_TYPE_IMU,
} sl_parameter_type_t;

typedef struct {
  float x1, y1, x2, y2;
} sl_bbox_xyxy_t;

typedef struct {
  float x, y, w, h;
} sl_bbox_xywh_t;

typedef struct {
  float y1, x1, y2, x2;
} sl_bbox_yxyx_t;

typedef struct {
  sl_bbox_format_t box_format;
  union {
    sl_bbox_xyxy_t xyxy;
    sl_bbox_xywh_t xywh;
    sl_bbox_yxyx_t yxyx;
  } box;
  int class_id;
  float score;
} sl_object_detection_t;

typedef struct {
  sl_parameter_type_t type;
  uint32_t average_window_duration_ms;
  uint32_t minimum_count;
  const int* detection_threshold;
  size_t detection_threshold_count;
  uint32_t suppression_ms;
  float sensitivity;
  bool ignore_underscore_labels;
  bool verbose_model_output_logs;
  uint32_t inference_interval_ms;
  uint32_t max_category_count;
  uint32_t max_result_count;
} sl_post_audio_config_t;

typedef struct {
  sl_parameter_type_t type;
  uint32_t camera_image_width;
  uint32_t camera_image_height;
  uint32_t camera_image_channels;
  sl_color_space_t color_space;
  sl_resize_type_t resize_type;
  uint32_t model_input_width;
  uint32_t model_input_height;
  bool manual_config_enable;
  float samplewise_norm_rescale;
  int samplewise_norm_mean_and_std;
  bool crop_use_lut;
  uint32_t buffer_count;
  int mean_threshold;
} sl_fe_video_config_t;

// Video post (`parameters.postprocessing` / `ImagePostprocessingBlock` / `type: video`).
typedef struct {
  sl_parameter_type_t type;
  const float* score_threshold;
  size_t score_threshold_count;
  float nms_iou_threshold;
  uint32_t max_detections;
  sl_bbox_format_t box_format;
  const int* ignore_class_ids;
  size_t ignore_class_ids_count;
  bool upsample_to_cam;
  int32_t average_window_duration_ms;
  int32_t minimum_count;
  const int* detection_threshold;
  size_t detection_threshold_count;
  int32_t suppression_ms;
  float sensitivity;
  bool ignore_underscore_labels;
  bool verbose_model_output_logs;
  int32_t inference_interval_ms;
  uint32_t max_category_count;
  uint32_t max_result_count;
} sl_post_video_config_t;

typedef struct {
  sl_parameter_type_t type;
  uint32_t sample_rate_hz;
  uint32_t window_size_ms;
} sl_fe_imu_config_t;

// Emitted from mlconf `parameters.model` (classes / latency only; no name/version/date in mlconf).
typedef struct {
  const char* const* classes;
  size_t num_classes;
  int latency_ms;
} sl_ml_model_info_params_t;

