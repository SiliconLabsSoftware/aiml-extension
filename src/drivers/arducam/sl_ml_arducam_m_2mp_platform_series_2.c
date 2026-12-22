/***************************************************************************//**
 * @file
 * @brief ArduCAM M-2MP hardware layer (Series 2).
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

#include "em_device.h"
#include "em_cmu.h"
#include "em_gpio.h"
#include "em_i2c.h"
#include "em_usart.h"

#include "sl_dma_channel.h"
#include "sl_ml_arducam_m_2mp_driver.h"
#include "sli_ml_arducam_m_2mp_platform.h"

#define SL_CONCAT_IMPL(A, B, C) A ## B ## C
#define SL_CONCAT(A, B, C)      SL_CONCAT_IMPL(A, B, C)

#define I2C_CLOCK(N) SL_CONCAT(cmuClock_I2C, N, )
#define I2C_PORT(N) SL_CONCAT(I2C, N, )
#define USART_CLOCK(N) SL_CONCAT(cmuClock_USART, N, )
#define USART_PORT(N) SL_CONCAT(USART, N, )
#define USART_RX_DMA_SIGNAL(N) SL_CONCAT(SL_DMA_SIGNAL_USART, N, _RXDATAV)
#define USART_TX_DMA_SIGNAL(N) SL_CONCAT(SL_DMA_SIGNAL_USART, N, _TXBL)

sl_status_t sli_arducam_hw_init(void)
{
  CMU_ClockEnable(cmuClock_GPIO, true);
#if defined(_CMU_HFPERCLKEN0_MASK)
  CMU_ClockEnable(cmuClock_HFPER, true);
#endif

  // ---------------------------------------------------
  // Initialize SPI interface
  // ---------------------------------------------------
  CMU_ClockEnable(USART_CLOCK(ARDUCAM_USART_PERIPHERAL_NO), true);

  GPIO_PinModeSet(ARDUCAM_USART_CLK_PORT, ARDUCAM_USART_CLK_PIN, gpioModePushPull, 0);
  GPIO_PinModeSet(ARDUCAM_USART_CS_PORT, ARDUCAM_USART_CS_PIN, gpioModePushPull, 1);
  GPIO_PinModeSet(ARDUCAM_USART_TX_PORT, ARDUCAM_USART_TX_PIN, gpioModePushPull, 1);
  GPIO_PinModeSet(ARDUCAM_USART_RX_PORT, ARDUCAM_USART_RX_PIN, gpioModeInput, 1);

  USART_InitSync_TypeDef usart_config = USART_INITSYNC_DEFAULT;
  usart_config.master       = true;
  usart_config.baudrate     = 1000000;
  usart_config.autoCsEnable = true;
  usart_config.clockMode    = usartClockMode0;
  usart_config.msbf         = true;
  usart_config.enable       = usartDisable;
  USART_InitSync(USART_PORT(ARDUCAM_USART_PERIPHERAL_NO), &usart_config);

  // Set USART pin locations
#if defined(_SILICON_LABS_32B_SERIES_2)
  GPIO->USARTROUTE[ARDUCAM_USART_PERIPHERAL_NO].ROUTEEN = GPIO_USART_ROUTEEN_TXPEN
                                                          | GPIO_USART_ROUTEEN_RXPEN
                                                          | GPIO_USART_ROUTEEN_CLKPEN;

  GPIO->USARTROUTE[ARDUCAM_USART_PERIPHERAL_NO].TXROUTE =
    ((uint32_t)ARDUCAM_USART_TX_PORT << _GPIO_USART_TXROUTE_PORT_SHIFT)
    | ((uint32_t)ARDUCAM_USART_TX_PIN << _GPIO_USART_TXROUTE_PIN_SHIFT);

  GPIO->USARTROUTE[ARDUCAM_USART_PERIPHERAL_NO].RXROUTE =
    ((uint32_t)ARDUCAM_USART_RX_PORT << _GPIO_USART_RXROUTE_PORT_SHIFT)
    | ((uint32_t)ARDUCAM_USART_RX_PIN << _GPIO_USART_RXROUTE_PIN_SHIFT);

  GPIO->USARTROUTE[ARDUCAM_USART_PERIPHERAL_NO].CLKROUTE =
    ((uint32_t)ARDUCAM_USART_CLK_PORT << _GPIO_USART_CLKROUTE_PORT_SHIFT)
    | ((uint32_t)ARDUCAM_USART_CLK_PIN << _GPIO_USART_CLKROUTE_PIN_SHIFT);
#else
  USART_PORT(ARDUCAM_USART_PERIPHERAL_NO)->ROUTEPEN =
    USART_ROUTEPEN_CLKPEN | USART_ROUTEPEN_TXPEN | USART_ROUTEPEN_RXPEN;
  USART_PORT(ARDUCAM_USART_PERIPHERAL_NO)->ROUTELOC0 =
    ((ARDUCAM_USART_CLK_LOC << _USART_ROUTELOC0_CLKLOC_SHIFT)
     | (ARDUCAM_USART_TX_LOC << _USART_ROUTELOC0_TXLOC_SHIFT)
     | (ARDUCAM_USART_RX_LOC << _USART_ROUTELOC0_RXLOC_SHIFT));
#endif

  // Enable USART
  USART_Enable(USART_PORT(ARDUCAM_USART_PERIPHERAL_NO), usartEnable);

  // ---------------------------------------------------
  // Initialize I2C interface
  // ---------------------------------------------------
  CMU_ClockEnable(I2C_CLOCK(ARDUCAM_I2C_PERIPHERAL_NO), true);

  GPIO_PinModeSet(ARDUCAM_I2C_SCL_PORT, ARDUCAM_I2C_SCL_PIN, gpioModeWiredAndPullUp, 1);
  GPIO_PinModeSet(ARDUCAM_I2C_SDA_PORT, ARDUCAM_I2C_SDA_PIN, gpioModeWiredAndPullUp, 1);

  /* In some situations, after a reset during an I2C transfer, the slave
     device may be left in an unknown state. Send 9 clock pulses to
     set slave in a defined state. */
  for (int i = 0; i < 9; i++) {
    GPIO_PinOutClear(ARDUCAM_I2C_SCL_PORT, ARDUCAM_I2C_SCL_PIN);
    ARDUCAM_DELAY_US(100);
    GPIO_PinOutSet(ARDUCAM_I2C_SCL_PORT, ARDUCAM_I2C_SCL_PIN);
    ARDUCAM_DELAY_US(100);
  }

  /* Enable pins and set location */
#if defined(_SILICON_LABS_32B_SERIES_2)
  GPIO->I2CROUTE[ARDUCAM_I2C_PERIPHERAL_NO].ROUTEEN =
    GPIO_I2C_ROUTEEN_SDAPEN | GPIO_I2C_ROUTEEN_SCLPEN;
  GPIO->I2CROUTE[ARDUCAM_I2C_PERIPHERAL_NO].SCLROUTE =
    (uint32_t)((ARDUCAM_I2C_SCL_PIN << _GPIO_I2C_SCLROUTE_PIN_SHIFT)
               | (ARDUCAM_I2C_SCL_PORT << _GPIO_I2C_SCLROUTE_PORT_SHIFT));
  GPIO->I2CROUTE[ARDUCAM_I2C_PERIPHERAL_NO].SDAROUTE =
    (uint32_t)((ARDUCAM_I2C_SDA_PIN << _GPIO_I2C_SDAROUTE_PIN_SHIFT)
               | (ARDUCAM_I2C_SDA_PORT << _GPIO_I2C_SDAROUTE_PORT_SHIFT));
#else
  I2C_PORT(ARDUCAM_I2C_PERIPHERAL_NO)->ROUTEPEN = I2C_ROUTEPEN_SDAPEN | I2C_ROUTEPEN_SCLPEN;
  I2C_PORT(ARDUCAM_I2C_PERIPHERAL_NO)->ROUTELOC0 =
    (uint32_t)((ARDUCAM_I2C_SDA_LOC << _I2C_ROUTELOC0_SDALOC_SHIFT)
               | (ARDUCAM_I2C_SCL_LOC << _I2C_ROUTELOC0_SCLLOC_SHIFT));
#endif

  I2C_Init_TypeDef i2c_config = I2C_INIT_DEFAULT;
  i2c_config.enable = true;
  i2c_config.master = true;
  i2c_config.freq = I2C_FREQ_STANDARD_MAX;
  i2c_config.refFreq = 0;
  i2c_config.clhr = i2cClockHLRStandard;
  I2C_Init(I2C_PORT(ARDUCAM_I2C_PERIPHERAL_NO), &i2c_config);

  return SL_STATUS_OK;
}

sl_status_t sli_arducam_hw_deinit(void)
{
  I2C_Reset(I2C_PORT(ARDUCAM_I2C_PERIPHERAL_NO));
  USART_Reset(USART_PORT(ARDUCAM_USART_PERIPHERAL_NO));
  CMU_ClockEnable(I2C_CLOCK(ARDUCAM_I2C_PERIPHERAL_NO), false);
  CMU_ClockEnable(USART_CLOCK(ARDUCAM_USART_PERIPHERAL_NO), false);
  return SL_STATUS_OK;
}

uint8_t sli_arducam_spi_transfer(uint8_t data)
{
  return USART_SpiTransfer(USART_PORT(ARDUCAM_USART_PERIPHERAL_NO), data);
}

void sli_arducam_cs_assert(void)
{
  GPIO_PinOutClear(ARDUCAM_USART_CS_PORT, ARDUCAM_USART_CS_PIN);
}

void sli_arducam_cs_release(void)
{
  GPIO_PinOutSet(ARDUCAM_USART_CS_PORT, ARDUCAM_USART_CS_PIN);
}

void sli_arducam_spi_bus_delay(void)
{
}

void sli_arducam_spi_dma_irq_enable(bool enable)
{
#if defined(_SILICON_LABS_32B_SERIES_2)
  if (enable) {
    LDMA->IEN_SET = (1 << arducam_context.dma_rx_channel);
  } else {
    LDMA->IEN_CLR = (1 << arducam_context.dma_rx_channel);
  }
#else
  if (enable) {
    LDMA->IEN |= (1 << arducam_context.dma_rx_channel);
  } else {
    LDMA->IEN &= ~(1 << arducam_context.dma_rx_channel);
  }
#endif
}

sl_status_t sli_arducam_i2c_do_transfer(I2C_TransferSeq_TypeDef *seq)
{
  I2C_TransferReturn_TypeDef ret;
  uint32_t timeout = 300000;

  /* Do a polled transfer */
  ret = I2C_TransferInit(I2C_PORT(ARDUCAM_I2C_PERIPHERAL_NO), seq);
  while (ret == i2cTransferInProgress && timeout--) {
    ret = I2C_Transfer(I2C_PORT(ARDUCAM_I2C_PERIPHERAL_NO));
  }

  return (ret == i2cTransferDone) ? SL_STATUS_OK : SL_STATUS_BUS_ERROR;
}

void *sli_arducam_dma_spi_rx_reg_addr(void)
{
  return (void *)&USART_PORT(ARDUCAM_USART_PERIPHERAL_NO)->RXDATA;
}

void *sli_arducam_dma_spi_tx_reg_addr(void)
{
  return (void *)&USART_PORT(ARDUCAM_USART_PERIPHERAL_NO)->TXDATA;
}

sl_status_t sli_arducam_dma_connect_rx(sl_dma_channel_handle_t *rx_handle)
{
  return sl_dma_channel_set_peripheral_signal(rx_handle,
                                              USART_RX_DMA_SIGNAL(ARDUCAM_USART_PERIPHERAL_NO));
}

sl_status_t sli_arducam_dma_connect_tx(sl_dma_channel_handle_t *tx_handle)
{
  return sl_dma_channel_set_peripheral_signal(tx_handle,
                                              USART_TX_DMA_SIGNAL(ARDUCAM_USART_PERIPHERAL_NO));
}
