/***************************************************************************//**
 * @file
 * @brief Silicon Labs ArduCAM peripheral configuration (Series 3).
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

#ifndef SL_ML_ARDUCAM_CONFIG_SERIES_3_H
#define SL_ML_ARDUCAM_CONFIG_SERIES_3_H

#include "sl_gpio.h"
#include "sl_i2cspm_instances.h"

#if defined(SL_I2CSPM_MIKROE_PRESENT)
#include "sl_i2cspm_mikroe_config.h"

#define ARDUCAM_I2C_PERIPHERAL                  SL_I2CSPM_MIKROE_PERIPHERAL
#define ARDUCAM_I2C_PERIPHERAL_NO               SL_I2CSPM_MIKROE_PERIPHERAL_NO

#define ARDUCAM_I2C_SDA_PORT                    SL_I2CSPM_MIKROE_SDA_PORT
#define ARDUCAM_I2C_SDA_PIN                     SL_I2CSPM_MIKROE_SDA_PIN

#define ARDUCAM_I2C_SCL_PORT                    SL_I2CSPM_MIKROE_SCL_PORT
#define ARDUCAM_I2C_SCL_PIN                     SL_I2CSPM_MIKROE_SCL_PIN

#include "sl_spidrv_eusart_mikroe_config.h"

#define ARDUCAM_USART_PERIPHERAL                SL_SPIDRV_EUSART_MIKROE_PERIPHERAL
#define ARDUCAM_USART_PERIPHERAL_NO             SL_SPIDRV_EUSART_MIKROE_PERIPHERAL_NO

#define ARDUCAM_USART_CLK_PORT                  SL_SPIDRV_EUSART_MIKROE_SCLK_PORT
#define ARDUCAM_USART_CLK_PIN                   SL_SPIDRV_EUSART_MIKROE_SCLK_PIN

#define ARDUCAM_USART_RX_PORT                   SL_SPIDRV_EUSART_MIKROE_RX_PORT
#define ARDUCAM_USART_RX_PIN                    SL_SPIDRV_EUSART_MIKROE_RX_PIN

#define ARDUCAM_USART_TX_PORT                   SL_SPIDRV_EUSART_MIKROE_TX_PORT
#define ARDUCAM_USART_TX_PIN                    SL_SPIDRV_EUSART_MIKROE_TX_PIN

#define ARDUCAM_USART_CS_PORT                   SL_SPIDRV_EUSART_MIKROE_CS_PORT
#define ARDUCAM_USART_CS_PIN                    SL_SPIDRV_EUSART_MIKROE_CS_PIN

#elif defined(SL_I2CSPM_SENSOR_PRESENT)

#include "sl_i2cspm_sensor_config.h"

#define ARDUCAM_I2C_PERIPHERAL                  SL_I2CSPM_SENSOR_PERIPHERAL
#define ARDUCAM_I2C_PERIPHERAL_NO               SL_I2CSPM_SENSOR_PERIPHERAL_NO

#define ARDUCAM_I2C_SDA_PORT                    SL_I2CSPM_SENSOR_SDA_PORT
#define ARDUCAM_I2C_SDA_PIN                     SL_I2CSPM_SENSOR_SDA_PIN

#define ARDUCAM_I2C_SCL_PORT                    SL_I2CSPM_SENSOR_SCL_PORT
#define ARDUCAM_I2C_SCL_PIN                     SL_I2CSPM_SENSOR_SCL_PIN

#include "sl_spidrv_eusart_exp_config.h"

#define ARDUCAM_USART_PERIPHERAL                SL_SPIDRV_EUSART_EXP_PERIPHERAL
#define ARDUCAM_USART_PERIPHERAL_NO             SL_SPIDRV_EUSART_EXP_PERIPHERAL_NO
#define ARDUCAM_USART_CLK_PORT                  SL_SPIDRV_EUSART_EXP_SCLK_PORT
#define ARDUCAM_USART_CLK_PIN                   SL_SPIDRV_EUSART_EXP_SCLK_PIN
#define ARDUCAM_USART_RX_PORT                   SL_SPIDRV_EUSART_EXP_RX_PORT
#define ARDUCAM_USART_RX_PIN                    SL_SPIDRV_EUSART_EXP_RX_PIN
#define ARDUCAM_USART_TX_PORT                   SL_SPIDRV_EUSART_EXP_TX_PORT
#define ARDUCAM_USART_TX_PIN                    SL_SPIDRV_EUSART_EXP_TX_PIN
#define ARDUCAM_USART_CS_PORT                   SL_SPIDRV_EUSART_EXP_CS_PORT
#define ARDUCAM_USART_CS_PIN                    SL_SPIDRV_EUSART_EXP_CS_PIN

#else
#error "ArduCAM on Series 3 requires i2cspm mikroe or sensor instance"
#endif

#endif // SL_ML_ARDUCAM_CONFIG_SERIES_3_H
