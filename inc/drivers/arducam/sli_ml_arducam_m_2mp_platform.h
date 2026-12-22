/***************************************************************************//**
 * @file sli_ml_arducam_m_2mp_platform.h
 * @brief Internal ArduCAM M-2MP hardware hooks (Series 2 / Series 3).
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

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "sl_status.h"
#include "sl_dma_channel.h"
#include "em_device.h"

#if defined(_SILICON_LABS_32B_SERIES_3)
#include "sl_i2cspm.h"
#else
#include "em_i2c.h"
#endif

/***************************************************************************//**
 * @brief
 *    Initialize board pins and SPI (and I2C on Series 2) for the ArduCAM shield.
 *
 * @details
 *    Series 2 enables GPIO and USART sync SPI at 1 MHz with hardware auto-CS on the
 *    USART route, initializes I2C master at standard speed (including SCL recovery
 *    pulses), and routes pins from @c sl_ml_arducam_config_series_2.h.
 *    Series 3 enables GPIO and EUSART SPI at 1 MHz with application-driven CS,
 *    routes EUSART pins, and leaves I2C to the I2CSPM component
 *    (@c sl_ml_arducam_config_series_3.h).
 *
 * @retval SL_STATUS_OK Hardware initialized successfully.
 ******************************************************************************/
sl_status_t sli_arducam_hw_init(void);

/***************************************************************************//**
 * @brief
 *    Shut down ArduCAM SPI peripherals and disable related bus clocks.
 *
 * @details
 *    Series 2 resets I2C and USART instances and disables their peripheral clocks.
 *    Series 3 resets the EUSART instance and disables its bus clock. I2C teardown on
 *    Series 3 is owned by I2CSPM.
 *
 * @retval SL_STATUS_OK Hardware deinitialized successfully.
 ******************************************************************************/
sl_status_t sli_arducam_hw_deinit(void);

/***************************************************************************//**
 * @brief
 *    Exchange one byte on the ArduCAM SPI bus.
 *
 * @param[in] data
 *    Byte to transmit on MOSI.
 *
 * @return
 *    Byte received on MISO during the transfer.
 ******************************************************************************/
uint8_t sli_arducam_spi_transfer(uint8_t data);

/***************************************************************************//**
 * @brief
 *    Drive the ArduCAM chip-select GPIO active (low).
 ******************************************************************************/
void sli_arducam_cs_assert(void);

/***************************************************************************//**
 * @brief
 *    Release the ArduCAM chip-select GPIO (high).
 ******************************************************************************/
void sli_arducam_cs_release(void);

/***************************************************************************//**
 * @brief
 *    Optional delay between SPI transactions when CS framing requires it.
 *
 * @details
 *    No-op on Series 2. Series 3 waits 5 us after CS edges for shield timing.
 ******************************************************************************/
void sli_arducam_spi_bus_delay(void);

/***************************************************************************//**
 * @brief
 *    Enable or disable the LDMA interrupt for the ArduCAM SPI RX DMA channel.
 *
 * @param[in] enable
 *    @c true to unmask the RX channel in @c arducam_context; @c false to mask it.
 ******************************************************************************/
void sli_arducam_spi_dma_irq_enable(bool enable);

/***************************************************************************//**
 * @brief
 *    Run one I2C transfer sequence for sensor register access.
 *
 * @details
 *    Series 2 performs a polled @c I2C_Transfer on the configured I2C peripheral
 *    with a fixed iteration timeout. Series 3 delegates to @c I2CSPM_Transfer on
 *    @c ARDUCAM_I2C_PERIPHERAL.
 *
 * @param[in] seq
 *    Transfer descriptor (must be non-NULL).
 *
 * @retval SL_STATUS_OK Transfer completed (@c i2cTransferDone).
 * @retval SL_STATUS_BUS_ERROR Transfer failed or timed out.
 ******************************************************************************/
sl_status_t sli_arducam_i2c_do_transfer(I2C_TransferSeq_TypeDef *seq);

/***************************************************************************//**
 * @brief
 *    Return the USART/EUSART @c RXDATA register address for SPI RX DMA.
 *
 * @return
 *    Pointer suitable as a DMA peripheral source for incoming SPI bytes.
 ******************************************************************************/
void *sli_arducam_dma_spi_rx_reg_addr(void);

/***************************************************************************//**
 * @brief
 *    Return the USART/EUSART @c TXDATA register address for SPI TX DMA.
 *
 * @return
 *    Pointer suitable as a DMA peripheral destination for outgoing SPI bytes.
 ******************************************************************************/
void *sli_arducam_dma_spi_tx_reg_addr(void);

/***************************************************************************//**
 * @brief
 *    Bind an RX DMA channel to the ArduCAM SPI peripheral request signal.
 *
 * @param[in] rx_handle
 *    Allocated DMA channel handle (must be non-NULL).
 *
 * @retval SL_STATUS_OK Peripheral signal configured on @p rx_handle.
 ******************************************************************************/
sl_status_t sli_arducam_dma_connect_rx(sl_dma_channel_handle_t *rx_handle);

/***************************************************************************//**
 * @brief
 *    Bind a TX DMA channel to the ArduCAM SPI peripheral request signal.
 *
 * @param[in] tx_handle
 *    Allocated DMA channel handle (must be non-NULL).
 *
 * @retval SL_STATUS_OK Peripheral signal configured on @p tx_handle.
 ******************************************************************************/
sl_status_t sli_arducam_dma_connect_tx(sl_dma_channel_handle_t *tx_handle);
