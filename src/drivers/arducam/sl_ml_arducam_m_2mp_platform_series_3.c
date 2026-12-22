/***************************************************************************//**
 * @file
 * @brief ArduCAM M-2MP hardware layer (Series 3).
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
#include "sl_clock_manager.h"
#include "sl_device_peripheral.h"
#include "sl_hal_eusart.h"
#include "sl_hal_ldma.h"
#include "sl_gpio.h"

#include "sl_dma_channel.h"
#include "sl_ml_arducam_m_2mp_driver.h"
#include "sli_ml_arducam_m_2mp_platform.h"

#define SL_CONCAT_IMPL(A, B, C) A ## B ## C
#define SL_CONCAT(A, B, C)      SL_CONCAT_IMPL(A, B, C)

#define EUSART_RX_DMA_SIGNAL(N) SL_CONCAT(SL_DMA_SIGNAL_EUSART, N, _RXFL)
#define EUSART_TX_DMA_SIGNAL(N) SL_CONCAT(SL_DMA_SIGNAL_EUSART, N, _TXFL)

sl_status_t sli_arducam_hw_init(void)
{
  // ---------------------------------------------------
  // Initialize SPI interface (EUSART)
  // ---------------------------------------------------
  sl_peripheral_t eusart_peri = SL_CONCAT(SL_PERIPHERAL_EUSART, ARDUCAM_USART_PERIPHERAL_NO, );
  sl_bus_clock_t eusart_bus_clock;
  sl_gpio_t gpio_clk = { .port = ARDUCAM_USART_CLK_PORT, .pin = ARDUCAM_USART_CLK_PIN };
  sl_gpio_t gpio_cs  = { .port = ARDUCAM_USART_CS_PORT,  .pin = ARDUCAM_USART_CS_PIN };
  sl_gpio_t gpio_tx  = { .port = ARDUCAM_USART_TX_PORT,  .pin = ARDUCAM_USART_TX_PIN };
  sl_gpio_t gpio_rx  = { .port = ARDUCAM_USART_RX_PORT,  .pin = ARDUCAM_USART_RX_PIN };
  sl_hal_eusart_spi_advanced_config_t adv = SL_HAL_EUSART_SPI_ADVANCED_INIT_DEFAULT;
  sl_hal_eusart_spi_config_t cfg = SL_HAL_EUSART_SPI_MASTER_INIT_DEFAULT_HF;
  sl_clock_branch_t branch;
  uint32_t ref_freq = 0U;
  sl_status_t status;

  status = sl_clock_manager_enable_bus_clock(SL_BUS_CLOCK_GPIO);
  if (status != SL_STATUS_OK) {
    return status;
  }
  eusart_bus_clock = sl_device_peripheral_get_bus_clock(eusart_peri);
  status = sl_clock_manager_enable_bus_clock(eusart_bus_clock);
  if (status != SL_STATUS_OK) {
    return status;
  }

  // Enable GPIO/EUSART clocks and set MOSI, MISO, SCK, and CS pin modes.
  sl_gpio_set_pin_mode(&gpio_clk, SL_GPIO_MODE_PUSH_PULL, 0);
  sl_gpio_set_pin_mode(&gpio_cs, SL_GPIO_MODE_PUSH_PULL, 1);
  sl_gpio_set_pin_mode(&gpio_tx, SL_GPIO_MODE_PUSH_PULL, 1);
  sl_gpio_set_pin_mode(&gpio_rx, SL_GPIO_MODE_INPUT, 0);

  // Route SPI signals to board pins before enabling the peripheral.
  GPIO->EUSARTROUTE[ARDUCAM_USART_PERIPHERAL_NO].TXROUTE =
    ((uint32_t)ARDUCAM_USART_TX_PORT << _GPIO_EUSART_TXROUTE_PORT_SHIFT)
    | ((uint32_t)ARDUCAM_USART_TX_PIN << _GPIO_EUSART_TXROUTE_PIN_SHIFT);
  GPIO->EUSARTROUTE[ARDUCAM_USART_PERIPHERAL_NO].RXROUTE =
    ((uint32_t)ARDUCAM_USART_RX_PORT << _GPIO_EUSART_RXROUTE_PORT_SHIFT)
    | ((uint32_t)ARDUCAM_USART_RX_PIN << _GPIO_EUSART_RXROUTE_PIN_SHIFT);
  GPIO->EUSARTROUTE[ARDUCAM_USART_PERIPHERAL_NO].SCLKROUTE =
    ((uint32_t)ARDUCAM_USART_CLK_PORT << _GPIO_EUSART_SCLKROUTE_PORT_SHIFT)
    | ((uint32_t)ARDUCAM_USART_CLK_PIN << _GPIO_EUSART_SCLKROUTE_PIN_SHIFT);
  GPIO->EUSARTROUTE[ARDUCAM_USART_PERIPHERAL_NO].ROUTEEN =
    GPIO_EUSART_ROUTEEN_TXPEN | GPIO_EUSART_ROUTEEN_RXPEN | GPIO_EUSART_ROUTEEN_SCLKPEN;

  cfg.advanced_config = &adv;
  adv.msb_first = true;
  adv.auto_cs_enable = false;
  adv.force_load = false; /* SPIDRV master uses false; default true can desync SPI framing */
  cfg.clock_mode = SL_HAL_EUSART_CLOCK_MODE_0;
  branch = sl_device_peripheral_get_clock_branch(eusart_peri);
  status = sl_clock_manager_get_clock_branch_frequency(branch, &ref_freq);
  if (status != SL_STATUS_OK || ref_freq == 0U) {
    (void)sl_clock_manager_disable_bus_clock(eusart_bus_clock);
    return (status != SL_STATUS_OK) ? status : SL_STATUS_FAIL;
  }
  cfg.clock_div = sl_hal_eusart_spi_calculate_clock_div(ref_freq, 1000000);
  // Configure SPI mode 0 at 1 MHz (app-driven CS), then init and enable EUSART.
  sl_hal_eusart_init_spi(ARDUCAM_USART_PERIPHERAL, &cfg);
  sl_hal_eusart_enable(ARDUCAM_USART_PERIPHERAL);
  sl_hal_eusart_enable_rx(ARDUCAM_USART_PERIPHERAL);
  sl_hal_eusart_enable_tx(ARDUCAM_USART_PERIPHERAL);
  sl_hal_eusart_wait_sync(ARDUCAM_USART_PERIPHERAL, _EUSART_SYNCBUSY_MASK);

  /* Drop any stale RX FIFO bytes from enable/sync. */
  while (ARDUCAM_USART_PERIPHERAL->STATUS & EUSART_STATUS_RXFL) {
    (void)ARDUCAM_USART_PERIPHERAL->RXDATA;
  }

  /* i2cspm owns I2C init, clock, and pin routing on Series 3. */

  return SL_STATUS_OK;
}

sl_status_t sli_arducam_hw_deinit(void)
{
  sl_peripheral_t eusart_peri = SL_CONCAT(SL_PERIPHERAL_EUSART, ARDUCAM_USART_PERIPHERAL_NO, );
  sl_bus_clock_t eusart_bus_clock;

  sl_hal_eusart_reset(ARDUCAM_USART_PERIPHERAL);
  eusart_bus_clock = sl_device_peripheral_get_bus_clock(eusart_peri);
  return sl_clock_manager_disable_bus_clock(eusart_bus_clock);
}

uint8_t sli_arducam_spi_transfer(uint8_t data)
{
  return sl_hal_eusart_spi_tx_rx(ARDUCAM_USART_PERIPHERAL, data);
}

void sli_arducam_cs_assert(void)
{
  sl_gpio_t gpio_cs = { .port = ARDUCAM_USART_CS_PORT, .pin = ARDUCAM_USART_CS_PIN };
  sl_gpio_clear_pin(&gpio_cs);
}

void sli_arducam_cs_release(void)
{
  sl_gpio_t gpio_cs = { .port = ARDUCAM_USART_CS_PORT, .pin = ARDUCAM_USART_CS_PIN };
  sl_gpio_set_pin(&gpio_cs);
}

void sli_arducam_spi_bus_delay(void)
{
  ARDUCAM_DELAY_US(5);
}

void sli_arducam_spi_dma_irq_enable(bool enable)
{
  if (enable) {
    sl_hal_ldma_enable_interrupts(LDMA0, (1U << arducam_context.dma_rx_channel));
  } else {
    sl_hal_ldma_disable_interrupts(LDMA0, (1U << arducam_context.dma_rx_channel));
  }
}

sl_status_t sli_arducam_i2c_do_transfer(I2C_TransferSeq_TypeDef *seq)
{
  I2C_TransferReturn_TypeDef ret = I2CSPM_Transfer(ARDUCAM_I2C_PERIPHERAL, seq);
  return (ret == i2cTransferDone) ? SL_STATUS_OK : SL_STATUS_BUS_ERROR;
}

void *sli_arducam_dma_spi_rx_reg_addr(void)
{
  return (void *)&ARDUCAM_USART_PERIPHERAL->RXDATA;
}

void *sli_arducam_dma_spi_tx_reg_addr(void)
{
  return (void *)&ARDUCAM_USART_PERIPHERAL->TXDATA;
}

sl_status_t sli_arducam_dma_connect_rx(sl_dma_channel_handle_t *rx_handle)
{
  return sl_dma_channel_set_peripheral_signal(rx_handle,
                                              EUSART_RX_DMA_SIGNAL(ARDUCAM_USART_PERIPHERAL_NO));
}

sl_status_t sli_arducam_dma_connect_tx(sl_dma_channel_handle_t *tx_handle)
{
  return sl_dma_channel_set_peripheral_signal(tx_handle,
                                              EUSART_TX_DMA_SIGNAL(ARDUCAM_USART_PERIPHERAL_NO));
}
