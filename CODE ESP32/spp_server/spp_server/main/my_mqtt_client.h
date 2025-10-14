/*
 * mqtt_client.h
 *
 *  Created on: 2 июн. 2025 г.
 *      Author: ILYA
 */

#ifndef MAIN_MY_MQTT_CLIENT_H_
#define MAIN_MY_MQTT_CLIENT_H_



#include "esp_netif.h"
#include "mqtt_client.h"
#include "esp_log.h"

#define TAG "MQTT"

 void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data);
 void mqtt_app_start();
 void log_error_if_nonzero(const char *message, int error_code);
#endif /* MAIN_MY_MQTT_CLIENT_H_ */
