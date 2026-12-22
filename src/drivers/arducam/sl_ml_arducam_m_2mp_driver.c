/***************************************************************************//**
 * @file
 * @brief Silicon Labs Arducam camera peripheral driver.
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
#include "sl_dma_manager.h"
#include "sl_dma_channel.h"

#include "sl_ml_arducam.h"
#include "sl_ml_arducam_m_2mp_driver.h"
#include "sli_ml_arducam_m_2mp_platform.h"

static sl_dma_channel_handle_t tx_handle;
static sl_dma_channel_handle_t rx_handle;
static volatile bool is_first_dma_call;
static volatile bool tx_done = false;
static volatile bool dma_error = false;

/* DMA channel indices may be 0; track successful sl_dma_channel_init instead of channel != 0. */
static bool s_dma_rx_channel_in_use;
static bool s_dma_tx_channel_in_use;

static void sli_on_dma_rx_complete_irq_handler(sl_dma_channel_handle_t *handle,
                                                void *user_data,
                                                bool error,
                                                bool aborted);

static void tx_cb(sl_dma_channel_handle_t *handle, void *user_data,
                   bool error, bool aborted)
{
  (void)handle;
  (void)user_data;

  if (!error && !aborted) {
    tx_done = true;
  } else {
    dma_error = true;
  }
}

/***************************************************************************//**
 *  Driver function to initialize arducam camera
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_init(const arducam_config_t* config)
{
    sl_status_t status;

    status = sli_arducam_hw_init();
    if (status != SL_STATUS_OK) {
        return status;
    }

    // Allocate DMA channels for burst reads
    status = sl_dma_manager_allocate_channel(NULL, &arducam_context.dma_rx_channel);
    if (status != SL_STATUS_OK)
    {
        (void)slx_ml_arducam_driver_deinit();
        return SL_STATUS_NO_MORE_RESOURCE;
    }
    status = sl_dma_channel_init(&rx_handle, NULL, arducam_context.dma_rx_channel,
                                  sli_on_dma_rx_complete_irq_handler, NULL);
    if (status != SL_STATUS_OK)
    {
        sl_dma_channel_deinit(&rx_handle);
        sl_dma_manager_free_channel(NULL, arducam_context.dma_rx_channel);
        (void)slx_ml_arducam_driver_deinit();
        return status;
    }
    status = sli_arducam_dma_connect_rx(&rx_handle);
    if (status != SL_STATUS_OK)
    {
        sl_dma_channel_deinit(&rx_handle);
        sl_dma_manager_free_channel(NULL, arducam_context.dma_rx_channel);
        (void)slx_ml_arducam_driver_deinit();
        return status;
    }
    s_dma_rx_channel_in_use = true;

    status = sl_dma_manager_allocate_channel(NULL, &arducam_context.dma_tx_channel);
    if (status != SL_STATUS_OK)
    {
        sl_dma_channel_deinit(&rx_handle);
        sl_dma_manager_free_channel(NULL, arducam_context.dma_rx_channel);
        s_dma_rx_channel_in_use = false;
        (void)slx_ml_arducam_driver_deinit();
        return SL_STATUS_NO_MORE_RESOURCE;
    }
    status = sl_dma_channel_init(&tx_handle, NULL, arducam_context.dma_tx_channel,
                                  tx_cb, NULL);
    if (status != SL_STATUS_OK)
    {
        sl_dma_manager_free_channel(NULL, arducam_context.dma_tx_channel);
        sl_dma_channel_deinit(&rx_handle);
        sl_dma_manager_free_channel(NULL, arducam_context.dma_rx_channel);
        s_dma_rx_channel_in_use = false;
        (void)slx_ml_arducam_driver_deinit();
        return status;
    }
    status = sli_arducam_dma_connect_tx(&tx_handle);
    if (status != SL_STATUS_OK)
    {
        sl_dma_channel_deinit(&tx_handle);
        sl_dma_manager_free_channel(NULL, arducam_context.dma_tx_channel);
        sl_dma_channel_deinit(&rx_handle);
        sl_dma_manager_free_channel(NULL, arducam_context.dma_rx_channel);
        s_dma_rx_channel_in_use = false;
        (void)slx_ml_arducam_driver_deinit();
        return status;
    }
    s_dma_tx_channel_in_use = true;


    // ---------------------------------------------------
    // Initialize the OV2640
    // ---------------------------------------------------
    status = slx_ml_ov2640_init(config);
    if(status != SL_STATUS_OK)
    {
        (void)slx_ml_arducam_driver_deinit();
        return status;
    }

    // ---------------------------------------------------
    // Configure the camera FIFO registers
    // ---------------------------------------------------
#define SPI_TEST_VALUE 0xBA
    uint8_t reg_value;

    reg_value = 0;
    slx_ml_arducam_driver_spi_read_reg(ARDUCHIP_REG_REV, &reg_value);


    if(reg_value != 0x73)
    {
        // Older Arducam versions do not require a dummy byte between the burst read command and RX data
        arducam_context.add_dummy_byte_to_burst_read = true;
    }

    reg_value = 0;
    slx_ml_arducam_driver_spi_write_reg(ARDUCHIP_REG_TEST1, SPI_TEST_VALUE);
    slx_ml_arducam_driver_spi_read_reg(ARDUCHIP_REG_TEST1, &reg_value);

    if(reg_value != SPI_TEST_VALUE)
    {
        (void)slx_ml_arducam_driver_deinit();
        return SL_STATUS_BUS_ERROR;
    }

    slx_ml_arducam_driver_spi_write_reg(ARDUCHIP_REG_FIFO, FIFO_CLEAR_MASK|FIFO_RDPTR_RST_MASK|FIFO_WRPTR_RST_MASK);
    slx_ml_arducam_driver_spi_set_bit(ARDUCHIP_REG_TIM, MODE_MASK);
    slx_ml_arducam_driver_spi_write_reg(ARDUCHIP_REG_FRAMES, 1);
    slx_ml_arducam_driver_spi_read_reg(ARDUCHIP_REG_FRAMES, &reg_value);

    if(reg_value != 1)
    {
        (void)slx_ml_arducam_driver_deinit();
        return SL_STATUS_BUS_ERROR;
    }

    return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Driver function to de-initialize arducam camera.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_deinit()
{
    sli_arducam_hw_deinit();

    if (s_dma_rx_channel_in_use)
    {
        sl_dma_channel_deinit(&rx_handle);
        sl_dma_manager_free_channel(NULL, arducam_context.dma_rx_channel);
        arducam_context.dma_rx_channel = 0;
        s_dma_rx_channel_in_use = false;
    }

    if (s_dma_tx_channel_in_use)
    {
        sl_dma_channel_deinit(&tx_handle);
        sl_dma_manager_free_channel(NULL, arducam_context.dma_tx_channel);
        arducam_context.dma_tx_channel = 0;
        s_dma_tx_channel_in_use = false;
    }

    return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Camera driver function used to write single i2c register.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_i2c_write_reg(uint8_t addr, uint8_t data)
{
    I2C_TransferSeq_TypeDef seq;
    //I2C_TransferReturn_TypeDef ret;
    uint8_t write_buffer[2] = {addr, data};

    seq.addr = OV2640_I2C_ADDRESS << 1;
    seq.flags = I2C_FLAG_WRITE;

    seq.buf[0].data = write_buffer;
    seq.buf[0].len  = 2;

    return sli_do_i2c_transfer(&seq);
}

/***************************************************************************//**
 *  Camera driver function used to read single i2c register.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_i2c_read_reg(uint8_t addr, uint8_t *val)
{
    I2C_TransferSeq_TypeDef seq;
    //I2C_TransferReturn_TypeDef ret;

    seq.addr = OV2640_I2C_ADDRESS << 1;
    seq.flags = I2C_FLAG_WRITE_READ;

    seq.buf[0].data = &addr;
    seq.buf[0].len  = 1;

    seq.buf[1].data = val;
    seq.buf[1].len  = 1;

    return sli_do_i2c_transfer(&seq);
}

/***************************************************************************//**
 *  Camera driver function used to write i2c registers.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_i2c_write_regs(
    const reg_addr_value_t *regs,
    const reg_addr_value_t *action_list,
    uint8_t action_list_len
)
{
    for(const reg_addr_value_t *addr_value = regs;; ++addr_value)
    {
        if(addr_value->address == REG_ADDR_ACTION)
        {
            if(addr_value->value == REG_ACTION_TERMINATE)
            {
                return SL_STATUS_OK;
            }
            else if(action_list == NULL)
            {
                return SL_STATUS_NULL_POINTER;
            }
            else if(addr_value->value >= action_list_len)
            {
                return SL_STATUS_HAS_OVERFLOWED;
            }
            else
            {
                const reg_addr_value_t *action = &action_list[addr_value->value];
                SL_VERIFY(slx_ml_arducam_driver_i2c_write_reg(action->address, action->value));
            }
        }
        else
        {
            SL_VERIFY(slx_ml_arducam_driver_i2c_write_reg(addr_value->address, addr_value->value));
        }
    }

    return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Camera driver function used to write single spi register.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_spi_write_reg(uint8_t addr, uint8_t data)
{
    sli_arducam_spi_dma_irq_enable(false);

    if(arducam_context.is_spi_active)
    {
        sli_arducam_spi_dma_irq_enable(true);
        return SL_STATUS_INVALID_STATE;
    }

    arducam_context.is_spi_active = true;

    sli_arducam_cs_assert();

    sli_arducam_spi_bus_delay();

    sli_arducam_spi_transfer(addr | ARDUCHIP_RW_FLAG);
    sli_arducam_spi_transfer(data);

    sli_arducam_spi_bus_delay();

    sli_arducam_cs_release();

    arducam_context.is_spi_active = false;

    sli_arducam_spi_dma_irq_enable(true);

    return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Camera driver function used to read single spi register.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_spi_read_reg(uint8_t addr, uint8_t *data_ptr)
{
    sli_arducam_spi_dma_irq_enable(false);

    if(arducam_context.is_spi_active)
    {
        sli_arducam_spi_dma_irq_enable(true);
        return SL_STATUS_INVALID_STATE;
    }

    arducam_context.is_spi_active = true;

    sli_arducam_cs_assert();

    sli_arducam_spi_bus_delay();

    sli_arducam_spi_transfer(addr);
    *data_ptr = sli_arducam_spi_transfer(0xFF);

    sli_arducam_spi_bus_delay();

    sli_arducam_cs_release();

    arducam_context.is_spi_active = false;

    sli_arducam_spi_dma_irq_enable(true);

    return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Clear specific bits on spi register.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_spi_clear_bit(uint8_t addr, uint8_t bits)
{
    uint8_t reg_value;

    SL_VERIFY(slx_ml_arducam_driver_spi_read_reg(addr, &reg_value));

    reg_value &= ~bits;

    SL_VERIFY(slx_ml_arducam_driver_spi_write_reg(addr, reg_value));

    return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Set specific bits on spi register.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_spi_set_bit(uint8_t addr, uint8_t bits)
{
    uint8_t reg_value;

    SL_VERIFY(slx_ml_arducam_driver_spi_read_reg(addr, &reg_value));

    reg_value |= bits;

    SL_VERIFY(slx_ml_arducam_driver_spi_write_reg(addr, reg_value));

    return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Camera driver function used to read spi buffer in burst mode.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_spi_burst_read(uint8_t *buffer, uint32_t length)
{
    sli_arducam_spi_dma_irq_enable(false);

    if(arducam_context.is_spi_active)
    {
        sli_arducam_spi_dma_irq_enable(true);
        return SL_STATUS_INVALID_STATE;
    }

    arducam_context.is_spi_active = true;

    sli_arducam_cs_assert();

    sli_arducam_spi_bus_delay();

    sli_arducam_spi_transfer(BURST_FIFO_READ);

    if(arducam_context.add_dummy_byte_to_burst_read)
    {
        sli_arducam_spi_transfer(0x00);
    }

    arducam_context.dma_length_remaining = length;
    arducam_context.dma_rx_ptr = buffer;
    is_first_dma_call = true;

    /* Must re-enable LDMA IRQ for the RX channel before DMA runs; polled SPI helpers do this, burst read must too. */
    sli_arducam_spi_dma_irq_enable(true);

    sli_on_dma_rx_complete_irq_handler(&rx_handle, NULL, false, false);


    return SL_STATUS_OK;
}

/***************************************************************************//**
 *  Provides camera buffer fifo size.
 ******************************************************************************/
sl_status_t slx_ml_arducam_driver_get_fifo_size(uint32_t *size_ptr)
{
    uint32_t size;
    sl_status_t status;
    uint8_t size_part;

    *size_ptr = 0;

    status = slx_ml_arducam_driver_spi_read_reg(FIFO_SIZE3, &size_part);
    if(status != SL_STATUS_OK)
    {
        return status;
    }

    size = size_part;
    size <<= 8;

    status = slx_ml_arducam_driver_spi_read_reg(FIFO_SIZE2, &size_part);
    if(status != SL_STATUS_OK)
    {
        return status;
    }

    size |= (uint32_t)size_part;
    size <<= 8;

    status = slx_ml_arducam_driver_spi_read_reg(FIFO_SIZE1, &size_part);
    if(status != SL_STATUS_OK)
    {
        return status;
    }

    size |= (uint32_t)size_part;

    if(size > MAX_IMAGE_SIZE)
    {
        return SL_STATUS_BUS_ERROR;
    }

    *size_ptr = size;

    return SL_STATUS_OK;
}

 /***************************************************************************//**
 *  Local Functions
 ******************************************************************************/

/***************************************************************************//**
 *  Driver function to transfer data to I2C peripheral.
 ******************************************************************************/
sl_status_t sli_do_i2c_transfer(I2C_TransferSeq_TypeDef *seq)
{
    return sli_arducam_i2c_do_transfer(seq);
}

/***************************************************************************//**
 *   Callback function for signalling completion for DMA.
 ******************************************************************************/
void sli_on_dma_rx_complete_irq_handler(sl_dma_channel_handle_t *handle,
                                         void *user_data,
                                         bool error,
                                         bool aborted)
{
#define MAX_DMA_LENGTH ((_LDMA_CH_CTRL_XFERCNT_MASK >> _LDMA_CH_CTRL_XFERCNT_SHIFT)+1)
    static uint8_t dummy_tx_buffer = 0;
    sl_status_t status;

    (void)user_data;

    if (error || aborted) {
        sli_arducam_cs_release();
        arducam_context.is_spi_active = false;
        dma_error = true;
        return;
    }

    if (!is_first_dma_call)
    {
        /* Advance by the chunk that just completed; last chunk may be < MAX_DMA_LENGTH. */
        uint32_t completed = MIN(MAX_DMA_LENGTH, arducam_context.dma_length_remaining);
        arducam_context.dma_rx_ptr += completed;
        arducam_context.dma_length_remaining -= completed;
    }
    is_first_dma_call = false;

    if(arducam_context.dma_length_remaining == 0)
    {
        sli_arducam_cs_release();
        arducam_context.state = CAMERA_STATE_READ_COMPLETE;
        arducam_context.is_spi_active = false;
        slx_ml_arducam_poll();
        return;
    }

    const uint32_t chunk_length = MIN(MAX_DMA_LENGTH, arducam_context.dma_length_remaining);

    status = sl_dma_channel_submit_transfer_p2m(&rx_handle,
                                                 sli_arducam_dma_spi_rx_reg_addr(),
                                                 arducam_context.dma_rx_ptr,
                                                 chunk_length,
                                                 SL_DMA_CTRL_SIZE_BYTE,
                                                 NULL);
    if (status != SL_STATUS_OK)
    {
        sli_arducam_cs_release();
        arducam_context.is_spi_active = false;
        dma_error = true;
        return;
    }

    status = sl_dma_channel_submit_transfer_m2p(&tx_handle,
                                                 (void *)&dummy_tx_buffer,
                                                 sli_arducam_dma_spi_tx_reg_addr(),
                                                 chunk_length,
                                                 SL_DMA_CTRL_SIZE_BYTE,
                                                 NULL);
    if (status != SL_STATUS_OK)
    {
        sli_arducam_cs_release();
        arducam_context.is_spi_active = false;
        dma_error = true;
        return;
    }
}
