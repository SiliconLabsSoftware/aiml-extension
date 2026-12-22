
#include <stdio.h>
#include "sl_bluetooth.h"
#include "gatt_db.h"
#include "ble_audio_classifier.h"

static void notify_keyword_detected(uint8_t class_id, uint8_t confidence);

static uint8_t advertising_set_handle = 0xff;

/**************************************************************************//**
 * Bluetooth stack event handler.
 * This overrides the dummy weak implementation.
 *
 * @param[in] evt Event coming from the Bluetooth stack.
 *****************************************************************************/
void sl_bt_on_event(sl_bt_msg_t *evt)
{
  sl_status_t sc;
  bd_addr address;
  uint8_t address_type;
  uint8_t system_id[8];

  switch (SL_BT_MSG_ID(evt->header)) {
    case sl_bt_evt_system_boot_id:
      printf("Bluetooth stack started, starting advertising\n");
      sc = sl_bt_system_get_identity_address(&address, &address_type);

      system_id[0] = address.addr[5];
      system_id[1] = address.addr[4];
      system_id[2] = address.addr[3];
      system_id[3] = 0xFF;
      system_id[4] = 0xFE;
      system_id[5] = address.addr[2];
      system_id[6] = address.addr[1];
      system_id[7] = address.addr[0];

      sc = sl_bt_gatt_server_write_attribute_value(gattdb_system_id,
                                                   0,
                                                   sizeof(system_id),
                                                   system_id);
      (void)sc;

      sc = sl_bt_advertiser_create_set(&advertising_set_handle);

      sc = sl_bt_legacy_advertiser_generate_data(advertising_set_handle,
                                                 sl_bt_advertiser_general_discoverable);

      sc = sl_bt_advertiser_set_timing(
        advertising_set_handle,
        160,
        160,
        0,
        0);

      sc = sl_bt_legacy_advertiser_start(advertising_set_handle,
                                         sl_bt_advertiser_connectable_scannable);
      if (sc != SL_STATUS_OK) {
        printf("Failed to start advertising, err:%lu\n", (unsigned long)sc);
      }

      ble_audio_classifier_set_detection_callback(notify_keyword_detected);
      break;

    case sl_bt_evt_connection_opened_id:
      printf("Connection opened\n");
      ble_audio_classifier_start();
      break;

    case sl_bt_evt_connection_closed_id:
      printf("Connection closed\n");
      ble_audio_classifier_stop();

      sc = sl_bt_legacy_advertiser_generate_data(advertising_set_handle,
                                                 sl_bt_advertiser_general_discoverable);

      sc = sl_bt_legacy_advertiser_start(advertising_set_handle,
                                         sl_bt_advertiser_connectable_scannable);
      (void)sc;
      break;

    case sl_bt_evt_gatt_server_attribute_value_id:
      break;

    case sl_bt_evt_gatt_server_characteristic_status_id:
      break;

    default:
      break;
  }
}

static void notify_keyword_detected(uint8_t class_id, uint8_t confidence)
{
  sl_status_t sc;
  uint8_t data[32];

  int len = sprintf((char*)data, "%u,%u", class_id, confidence);

  sc = sl_bt_gatt_server_write_attribute_value(gattdb_command,
                                               0,
                                               len,
                                               data);
  if (sc != SL_STATUS_OK) {
    printf("Failed to write GATT DB, err:%lu\n", (unsigned long)sc);
    return;
  }

  sc = sl_bt_gatt_server_notify_all(gattdb_command,
                                    len,
                                    data);
  if (sc != SL_STATUS_OK) {
    printf("Failed to send notification, err:%lu\n", (unsigned long)sc);
    return;
  }
}
