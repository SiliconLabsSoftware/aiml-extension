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
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <limits.h>
#include "sl_status.h"
#include "sl_memory_manager.h"
#include "sl_ml_image_feature_generation.h"
#include "sl_common.h"
#include "sl_sleeptimer.h"
#include "math.h"
#include "sl_ml_arducam.h"
#include "sl_ml_jlink_stream.hpp"

/*******************************************************************************
 ***************************  LOCAL VARIABLES   ********************************
 ******************************************************************************/

// Active video frontend (from sl_fe_video_config_t at configure time).
static sl_fe_video_config_t sli_fe_runtime_cfg;
static bool sli_fe_runtime_cfg_valid;

// Same values as the former SL_ML_* preprocessor macros, derived from sli_fe_runtime_cfg.
static size_t sli_model_input_img_buffer_length;
static uint32_t sli_cam_img_length;
static size_t sli_cam_input_img_buffer_length;
static uint16_t sli_crop_offset_x;
static uint16_t sli_crop_offset_y;
/** Minimum population std (same units as pixel 0..255) used as divisor floor; prevents Inf/NaN for uniform or near-uniform crops. */
static const float sli_image_feature_pop_std_floor = 1.0e-6f;
// Crop LUT/non-LUT indices are uint16_t-based and cannot address more pixels.
static const uint32_t sli_image_max_uint16_indexed_pixels = (uint32_t)UINT16_MAX;

static uint8_t *image_buffer;
static uint16_t *crop_buffer;

static sl_status_t sli_ml_validate_camera_index_range(const sl_fe_video_config_t *config)
{
  const uint32_t camera_pixel_count =
    ((uint32_t)config->camera_image_width * (uint32_t)config->camera_image_height);
  if (camera_pixel_count > sli_image_max_uint16_indexed_pixels) {
    printf("ERROR: Invalid camera resolution %u x %u (%" PRIu32 " pixels). "
           "uint16_t crop indices support at most %u pixels.\n",
           (unsigned)config->camera_image_width,
           (unsigned)config->camera_image_height,
           camera_pixel_count,
           (unsigned)sli_image_max_uint16_indexed_pixels);
    printf("       Reduce camera_image_width/height in video config to keep "
           "(width * height) <= %u.\n",
           (unsigned)sli_image_max_uint16_indexed_pixels);
    return SL_STATUS_INVALID_RANGE;
  }

  return SL_STATUS_OK;
}

static sl_status_t sli_ml_validate_video_config(const sl_fe_video_config_t *config)
{
  if (config->type != SL_ML_PARAMETER_TYPE_VIDEO
      || config->camera_image_width == 0U || config->camera_image_height == 0U
      || config->camera_image_width > UINT16_MAX || config->camera_image_height > UINT16_MAX
      || config->model_input_width == 0U || config->model_input_height == 0U
      || config->model_input_width > config->camera_image_width
      || config->model_input_height > config->camera_image_height
      || config->buffer_count == 0U) {
    printf("ERROR: Invalid video config (type %d, camera %ux%u, model %ux%u, buffers %u).\n",
           (int)config->type,
           (unsigned)config->camera_image_width,
           (unsigned)config->camera_image_height,
           (unsigned)config->model_input_width,
           (unsigned)config->model_input_height,
           (unsigned)config->buffer_count);
    return SL_STATUS_INVALID_PARAMETER;
  }

  // Camera captures RGB565 and the frontend converts it to 1-channel gray.
  if ((config->color_space != SL_ML_COLOR_SPACE_RGB && config->color_space != SL_ML_COLOR_SPACE_GRAY)
      || (config->camera_image_channels != 1U && config->camera_image_channels != 3U)
      || config->resize_type != SL_ML_RESIZE_TYPE_CROP) {
    printf("ERROR: Unsupported video config (color_space %d, channels %u, resize_type %d). "
           "Supported: RGB or GRAY, 1 or 3 channels, CROP.\n",
           (int)config->color_space,
           (unsigned)config->camera_image_channels,
           (int)config->resize_type);
    return SL_STATUS_NOT_SUPPORTED;
  }

  return sli_ml_validate_camera_index_range(config);
}

// Lengths and crop_use_lut must be cleared with the buffers so image helpers fail
// the num_elements check instead of dereferencing a NULL crop_buffer.
static void sli_ml_image_feature_generation_free_buffers(void)
{
  sl_free(image_buffer);
  sl_free(crop_buffer);
  image_buffer = NULL;
  crop_buffer = NULL;
  sli_fe_runtime_cfg_valid = false;
  sli_fe_runtime_cfg.crop_use_lut = false;
  sli_model_input_img_buffer_length = 0U;
  sli_cam_img_length = 0U;
  sli_cam_input_img_buffer_length = 0U;
}

sl_status_t sl_ml_image_feature_generation_frontend_init(const sl_fe_video_config_t *config)
{
  if (config == NULL) {
    return SL_STATUS_NULL_POINTER;
  }

  sl_status_t status = sli_ml_validate_video_config(config);
  if (status != SL_STATUS_OK) {
    return status;
  }

  // DMA capture uses image_buffer; deinit before free on reconfigure.
  (void)slx_ml_arducam_deinit();
  sli_ml_image_feature_generation_free_buffers();

  sli_fe_runtime_cfg = *config;
  sli_model_input_img_buffer_length =
    (size_t)config->model_input_width * (size_t)config->model_input_height;
  sli_cam_img_length = config->camera_image_width * config->camera_image_height;
  sli_cam_input_img_buffer_length = (size_t)sli_cam_img_length * 2U * (size_t)config->buffer_count;
  sli_crop_offset_x =
    (uint16_t)((config->camera_image_width - config->model_input_width) / 2U);
  sli_crop_offset_y =
    (uint16_t)((config->camera_image_height - config->model_input_height) / 2U);

  image_buffer = (uint8_t *)sl_calloc(sli_cam_input_img_buffer_length, sizeof(uint8_t));
  if (image_buffer == NULL) {
    sli_ml_image_feature_generation_free_buffers();
    return SL_STATUS_NO_MORE_RESOURCE;
  }

  if (config->crop_use_lut) {
    crop_buffer = (uint16_t *)sl_calloc(sli_model_input_img_buffer_length, sizeof(uint16_t));
    if (crop_buffer == NULL) {
      sli_ml_image_feature_generation_free_buffers();
      return SL_STATUS_NO_MORE_RESOURCE;
    }
  }

  sli_fe_runtime_cfg_valid = true;

  if (config->crop_use_lut) {
    sl_ml_image_crop_lut_init();
  }

  return SL_STATUS_OK;
}

/*******************************************************************************
 **************************   GLOBAL FUNCTIONS   *******************************
 ******************************************************************************/

/***************************************************************************//**
 *  Fills a TensorFlow tensor with feature data
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_fill_tensor(TfLiteTensor *input_tensor)
{
  if (input_tensor == NULL) {
    return SL_STATUS_NULL_POINTER;
  }

  size_t n_elements = 0;

  if (input_tensor->type == kTfLiteInt8) {
    n_elements = input_tensor->bytes / sizeof(int8_t);
  } else if (input_tensor->type == kTfLiteFloat32) {
    n_elements = input_tensor->bytes / sizeof(float);
  } else {
    return SL_STATUS_INVALID_PARAMETER;
  }

  uint8_t* cam_image_data;
  uint32_t image_size;
  // Retrieve the image from the camera
  sl_ml_retrieve_next_camera_image(&cam_image_data, &image_size);
  // This will also dump the image to the JLink stream if necessary
  sl_ml_dump_image(cam_image_data, image_size);
  // Convert color space to gray
  sl_ml_convert_rgb565_to_gray(cam_image_data);

  sl_status_t status = SL_STATUS_OK;
  float mean = 0.0f;
  float mean2 = 0.0f;

  if (sli_fe_runtime_cfg.samplewise_norm_mean_and_std || (sli_fe_runtime_cfg.mean_threshold != 0))
  {
    status = sl_ml_get_image_mean(cam_image_data, &mean, &mean2, n_elements);
    if (status != SL_STATUS_OK) {
      slx_ml_arducam_release_image();
      return status;
    }
  }

  if ((sli_fe_runtime_cfg.mean_threshold != 0) && (mean < sli_fe_runtime_cfg.mean_threshold))
  {
      printf("Image brightness is not sufficient. Skipping frame\n.");
      slx_ml_arducam_release_image();
      return SL_STATUS_INVALID_RANGE;
  }

  if (input_tensor->type == kTfLiteInt8) {
      status = sli_ml_image_feature_generation_get_image_quantized(
        cam_image_data,
        input_tensor->data.int8,
        n_elements
      );
  } else if(input_tensor -> type == kTfLiteFloat32) {
    if(sli_fe_runtime_cfg.samplewise_norm_rescale != 0) {
      status = sl_ml_image_feature_generation_get_image_scaled(
        cam_image_data,
        input_tensor->data.f,
        n_elements,
        sli_fe_runtime_cfg.samplewise_norm_rescale
      );
    } else if(sli_fe_runtime_cfg.samplewise_norm_mean_and_std) {
      status = sl_ml_image_feature_generation_get_image_mean_std_normalized(
        cam_image_data,
        input_tensor->data.f,
        mean,
        mean2,
        n_elements
      );
    } else {
      status = sl_ml_image_feature_generation_get_image_raw_float32(
        cam_image_data,
        input_tensor->data.f,
        n_elements
      );
    }

  } else {
    status = SL_STATUS_INVALID_PARAMETER;
  }
  slx_ml_arducam_release_image();

  return status;
}

void sl_ml_image_feature_generation_reset()
{
  slx_ml_arducam_deinit();
  sli_ml_image_feature_generation_free_buffers();
}

/*******************************************************************************
 **************************   LOCAL FUNCTIONS   ********************************
 ******************************************************************************/

 /***************************************************************************//**
 *  Function initializes arducam camera
 ******************************************************************************/
sl_status_t sl_ml_initialize_arducam_camera()
{
    sl_status_t status;
    status = sli_ml_validate_camera_index_range(&sli_fe_runtime_cfg);
    if (status != SL_STATUS_OK) {
      return status;
    }

    // Initialize the camera
    arducam_config_t cam_config = ARDUCAM_DEFAULT_CONFIG;
    cam_config.image_resolution.width = sli_fe_runtime_cfg.camera_image_width;//input_shape->data[2];//input_shape[2];
    cam_config.image_resolution.height = sli_fe_runtime_cfg.camera_image_height;//input_shape->data[1];//input_shape[1];
    cam_config.data_format = ARDUCAM_DATA_FORMAT_RGB565; //ARDUCAM_DATA_FORMAT_GRAYSCALE

    // Initialize the camera
    status = slx_ml_arducam_init(&cam_config, image_buffer, sli_cam_input_img_buffer_length);
    if(status != SL_STATUS_OK)
    {
        printf("Failed to initialize the camera (sl_status_t=0x%08" PRIX32 ")", (uint32_t)status);
        switch (status) {
          case SL_STATUS_ALREADY_INITIALIZED:
            printf(" = SL_STATUS_ALREADY_INITIALIZED: Camera driver already initialized.\n");
            break;
          case SL_STATUS_INVALID_PARAMETER:
            printf(" = SL_STATUS_INVALID_PARAMETER: Image buffer too small for a single frame "
                   "(need >= %u bytes per image).\n",
                   (unsigned)(sli_fe_runtime_cfg.camera_image_width * sli_fe_runtime_cfg.camera_image_height * 2));
            break;
          case SL_STATUS_NO_MORE_RESOURCE:
            printf(" = SL_STATUS_NO_MORE_RESOURCE: DMA channel allocation failed. "
                   "Check LDMA channel availability and sl_dma_manager configuration.\n");
            break;
          case SL_STATUS_BUS_ERROR:
            printf(" = SL_STATUS_BUS_ERROR: I2C/SPI bus communication failed. "
                   "Possible causes: Arduchip SPI register test mismatch, I2C NACK from sensor. "
                   "Check MOSI/MISO/SCK/CS wiring, Pin Tool config, or try slower SPI (ARDUCAM_USART_SPI_BITRATE).\n");
            break;
          case SL_STATUS_NOT_SUPPORTED:
            printf(" = SL_STATUS_NOT_SUPPORTED: OV2640 sensor not detected on I2C "
                   "(PID mismatch). Check sensor wiring and I2C address.\n");
            break;
          case SL_STATUS_INVALID_STATE:
            printf(" = SL_STATUS_INVALID_STATE: SPI peripheral was busy during register access.\n");
            break;
          case SL_STATUS_NULL_POINTER:
            printf(" = SL_STATUS_NULL_POINTER: Internal register write sequence error (null action list).\n");
            break;
          case SL_STATUS_HAS_OVERFLOWED:
            printf(" = SL_STATUS_HAS_OVERFLOWED: Internal register write sequence error (action index out of bounds).\n");
            break;
          default:
            printf(" Unexpected error. Check wiring, I2C/SPI pin config, USART/DMA usage, and board Pin Tool.\n");
            break;
        }
        return status;
    }

   // Start the image capturing DMA background
    status = slx_ml_arducam_start_capture();
    if(status != SL_STATUS_OK)
    {
        printf("Failed to start camera capture\n");
        return status;
    }

    return SL_STATUS_OK;
}

/***************************************************************************//**
 * Dump camera image to JLink stream
 ******************************************************************************/
void sl_ml_dump_image(const uint8_t* image_data, uint32_t image_length)
{
    bool connected = false;

    // Check if the Python script has connected
    slx_ml_jlink_stream::slx_ml_is_connected("image", &connected);
    if(connected)
    {
     slx_ml_jlink_stream::slx_ml_write_all("image", image_data, image_length);
    }
}

/***************************************************************************//**
 * Retrieve the next image from the camera
 ******************************************************************************/
void sl_ml_retrieve_next_camera_image(uint8_t** image_data, uint32_t *image_size)
{

    for(;;)
    {
        sl_status_t status = slx_ml_arducam_get_next_image(image_data, image_size);

        if(status == SL_STATUS_IN_PROGRESS)
        {
            // NOTE: Unfortunately, the camera doesn't not have a way to interrupt the MCU
            //       once an image is ready. So we must periodically poll the camera to check
            //       its status. This can be done by continuously calling arducam_get_next_image()
            //       OR arducam_poll() from a timer interrupt handler.
            sl_sleeptimer_delay_millisecond(5);
            continue;
        }
        else if(status != SL_STATUS_OK)
        {
            printf("ERROR: Failed to retrieve image\n");
            while (1)
            ;
        }
        break;
    }

}

/***************************************************************************//**
 *  Initialize LUT for crop image to required resolution.
 *  No-op when crop_use_lut is false.
 ******************************************************************************/
void sl_ml_image_crop_lut_init()
{
  if (!sli_fe_runtime_cfg_valid || !sli_fe_runtime_cfg.crop_use_lut) {
    return;
  }
  if (sli_ml_validate_camera_index_range(&sli_fe_runtime_cfg) != SL_STATUS_OK) {
    return;
  }

  uint16_t i_store_index, i_dst_index;
  uint16_t i_start_x = sli_crop_offset_x;
  uint16_t i_start_y = sli_crop_offset_y;
  uint16_t i_end_x   = (uint16_t)(i_start_x + sli_fe_runtime_cfg.model_input_width);
  uint16_t i_end_y   = (uint16_t)(i_start_y + sli_fe_runtime_cfg.model_input_height);

  for (uint16_t i_row = i_start_y; i_row < i_end_y; i_row++)
  {
    for (uint16_t i_col = i_start_x; i_col < i_end_x; i_col++)
    {
      i_store_index = i_col + i_row * sli_fe_runtime_cfg.camera_image_width;
      i_dst_index   = (i_col - i_start_x) + (i_row - i_start_y) * sli_fe_runtime_cfg.model_input_width;
      crop_buffer[i_dst_index] = i_store_index;
    }
  }
}

/***************************************************************************//**
 * buffer = (float)image_data / scaler
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_get_image_scaled(uint8_t *in_cam_image, float *buffer, size_t num_elements, float scaler)
{
  if (num_elements != sli_model_input_img_buffer_length) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  if (scaler == 0) {
    return SL_STATUS_INVALID_PARAMETER;
  }

if (sli_fe_runtime_cfg.crop_use_lut) {
  for (size_t i = 0; i < sli_model_input_img_buffer_length; i++) {
    buffer[i] = (float)in_cam_image[crop_buffer[i]] * scaler;
  }
} else {
  int dst_idx = 0;
  uint16_t cam_row_base = sli_crop_offset_y * sli_fe_runtime_cfg.camera_image_width + sli_crop_offset_x;
  for (uint32_t row = 0; row < sli_fe_runtime_cfg.model_input_height; row++) {
    for (uint32_t col = 0; col < sli_fe_runtime_cfg.model_input_width; col++) {
      buffer[dst_idx++] = (float)in_cam_image[cam_row_base + col] * scaler;
    }
    cam_row_base += sli_fe_runtime_cfg.camera_image_width;
  }
}

  return SL_STATUS_OK;
}
/***************************************************************************//**
 *  mean = sum(image_data)) / (width*height)
 ******************************************************************************/
sl_status_t sl_ml_get_image_mean(uint8_t *in_cam_image, float *mean, float *mean2, size_t num_elements)
{
  float count = 0.0f;

  if (num_elements != sli_model_input_img_buffer_length) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  *mean = 0.0f;
  *mean2 = 0.0f;

if (sli_fe_runtime_cfg.crop_use_lut) {
  for (size_t i = 0; i < sli_model_input_img_buffer_length; i++) {
    const float value = (float)in_cam_image[crop_buffer[i]];
    count += 1;
    const float delta = value - *mean;
    *mean += delta / count;
    const float delta2 = value - *mean;
    *mean2 += delta * delta2;
  }
} else {
  uint16_t cam_row_base = sli_crop_offset_y * sli_fe_runtime_cfg.camera_image_width + sli_crop_offset_x;
  for (uint32_t row = 0; row < sli_fe_runtime_cfg.model_input_height; row++) {
    for (uint32_t col = 0; col < sli_fe_runtime_cfg.model_input_width; col++) {
      const float value = (float)in_cam_image[cam_row_base + col];
      count += 1;
      const float delta = value - *mean;
      *mean += delta / count;
      const float delta2 = value - *mean;
      *mean2 += delta * delta2;
    }
    cam_row_base += sli_fe_runtime_cfg.camera_image_width;
  }
}

  return SL_STATUS_OK;
}
 /***************************************************************************//**
 *  buffer = ((float)image_data - mean(image_data)) / std(image_data)
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_get_image_mean_std_normalized(uint8_t *in_cam_image, float *buffer,float mean, float mean2, size_t num_elements)
{
  if (num_elements != sli_model_input_img_buffer_length) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  const float variance = fmaxf(mean2 / (float)num_elements, 0.0f);
  const float std = sqrtf(variance);
  const float std_effective = fmaxf(std, sli_image_feature_pop_std_floor);
  const float std_recip = 1.0f / std_effective;

if (sli_fe_runtime_cfg.crop_use_lut) {
  float* dst = buffer;
  for (size_t i = 0; i < sli_model_input_img_buffer_length; i++)
  {
    *dst++ = ((float)in_cam_image[crop_buffer[i]] - mean) * std_recip;
  }
} else {
  int dst_idx = 0;
  uint16_t cam_row_base = sli_crop_offset_y * sli_fe_runtime_cfg.camera_image_width + sli_crop_offset_x;
  for (uint32_t row = 0; row < sli_fe_runtime_cfg.model_input_height; row++) {
    for (uint32_t col = 0; col < sli_fe_runtime_cfg.model_input_width; col++) {
      buffer[dst_idx++] = ((float)in_cam_image[cam_row_base + col] - mean) * std_recip;
    }
    cam_row_base += sli_fe_runtime_cfg.camera_image_width;
  }
}

  return SL_STATUS_OK;
}


/***************************************************************************//**
 * @brief
 *    Retrieves the features quantized to signed integer numbers in the range
 *    -128 to 127 (int8) and copies them to the provided buffer.
 *
 *    @ref range_min and @ref range_max set the valid range of which values are
 *    quantized from.
 ******************************************************************************/
sl_status_t sli_ml_image_feature_generation_get_image_quantized(uint8_t *in_cam_image,
                                                                int8_t *buffer,
                                                                size_t num_elements
                                                              )
{
  if (num_elements != sli_model_input_img_buffer_length) {
    return SL_STATUS_INVALID_PARAMETER;
  }

if (sli_fe_runtime_cfg.crop_use_lut) {
  for (size_t i = 0; i < sli_model_input_img_buffer_length; i++) {
    int32_t value = (int32_t)in_cam_image[crop_buffer[i]] - 128;
    if (value < -128) { value = -128; }
    if (value >  127) { value =  127; }
    buffer[i] = (int8_t)value;
  }
} else {
  int dst_idx = 0;
  uint16_t cam_row_base = sli_crop_offset_y * sli_fe_runtime_cfg.camera_image_width + sli_crop_offset_x;
  for (uint32_t row = 0; row < sli_fe_runtime_cfg.model_input_height; row++) {
    for (uint32_t col = 0; col < sli_fe_runtime_cfg.model_input_width; col++) {
      int32_t value = (int32_t)in_cam_image[cam_row_base + col] - 128;
      if (value < -128) { value = -128; }
      if (value >  127) { value =  127; }
      buffer[dst_idx++] = (int8_t)value;
    }
    cam_row_base += sli_fe_runtime_cfg.camera_image_width;
  }
}

  return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Retrieves the image as type float and copies them to the provided buffer.
 ******************************************************************************/
sl_status_t sl_ml_image_feature_generation_get_image_raw_float32(uint8_t *in_cam_image, float *buffer, size_t num_elements)
{
  if (num_elements != sli_model_input_img_buffer_length) {
    return SL_STATUS_INVALID_PARAMETER;
  }

if (sli_fe_runtime_cfg.crop_use_lut) {
  for (size_t i = 0; i < sli_model_input_img_buffer_length; i++) {
    buffer[i] = (float)in_cam_image[crop_buffer[i]];
  }
} else {
  int dst_idx = 0;
  uint16_t cam_row_base = sli_crop_offset_y * sli_fe_runtime_cfg.camera_image_width + sli_crop_offset_x;
  for (uint32_t row = 0; row < sli_fe_runtime_cfg.model_input_height; row++) {
    for (uint32_t col = 0; col < sli_fe_runtime_cfg.model_input_width; col++) {
      buffer[dst_idx++] = (float)in_cam_image[cam_row_base + col];
    }
    cam_row_base += sli_fe_runtime_cfg.camera_image_width;
  }
}

  return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Function to convert image color space RGB565 to gray.
 ******************************************************************************/
void sl_ml_convert_rgb565_to_gray(uint8_t* img)
{
    const uint8_t *src = img;
    uint8_t *dst = img;

    for(uint32_t pixel_count = sli_cam_img_length; pixel_count > 0; --pixel_count)
    {
        uint16_t lb = src[0];
        uint16_t hb = src[1];
        uint16_t rgb565 = lb + (hb<<8);
        uint8_t r = (((rgb565 & 0xF800) >> 11) << 3);
        uint8_t g = (((rgb565 & 0x7E0) >> 5) << 2);
        uint8_t b = (((rgb565 & 0x1F)) << 3);
        //weighted rgb to grayscale conversion
        uint16_t val = ((0.2126 * r) + (0.7152 * g ) + (0.0722 * b));
        *dst++ = (val <= 255) ? (uint8_t)val : (uint8_t)255;
        src += 2;
    }
}
