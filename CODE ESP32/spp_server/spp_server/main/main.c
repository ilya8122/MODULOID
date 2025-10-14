/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include "esp_log.h"
#include "nvs_flash.h"
/* BLE */
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"

//#include "console/console.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "ble_spp_server.h"
#include "driver/uart.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "mods.h"

#include "w25q128.h"
#include "ws2812b.h"
#include <stdint.h>
#include "my_mqtt_client.h"
#include "mods.h"
#include "esp_mac.h"
#include "string.h"

#define CONFIG_ESP_WPA3_SAE_PWE_BOTH 1
#define CONFIG_ESP_WIFI_PW_ID ""
#define CONFIG_ESP_MAXIMUM_RETRY 1
#define CONFIG_ESP_WIFI_AUTH_WPA2_PSK 1
//30074156
#define TAG "W25Q128"

typedef struct CRGB {
	union {
		struct {
            union {
                uint8_t r;
             //  uint8_t red;
            };
            union {
                uint8_t g;
             //   uint8_t green;
            };
            union {
                uint8_t b;
            //    uint8_t blue;
            };
        };
		//uint8_t raw[3];
		uint32_t num;
	};
}CRGB;
int mod=0;


W25Q128_t dev;
CRGB leds[LED_MAX_NBER_LEDS]; //24 led 
uint8_t mac[6];
char mac_str[18];
TaskHandle_t xTaskHandle = NULL;

uint8_t ESP_WIFI_SSID[32]={0};                         /**< SSID of target AP. */
uint8_t ESP_WIFI_PASS[64]={0};   
uint8_t size_ssid[1]= {0};
uint8_t size_pwd[1]= {0};


#define EXAMPLE_ESP_MAXIMUM_RETRY  CONFIG_ESP_MAXIMUM_RETRY

#if CONFIG_ESP_WPA3_SAE_PWE_HUNT_AND_PECK
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_HUNT_AND_PECK
#define EXAMPLE_H2E_IDENTIFIER ""
#elif CONFIG_ESP_WPA3_SAE_PWE_HASH_TO_ELEMENT
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_HASH_TO_ELEMENT
#define EXAMPLE_H2E_IDENTIFIER CONFIG_ESP_WIFI_PW_ID
#elif CONFIG_ESP_WPA3_SAE_PWE_BOTH
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_BOTH
#define EXAMPLE_H2E_IDENTIFIER CONFIG_ESP_WIFI_PW_ID
#endif
#if CONFIG_ESP_WIFI_AUTH_OPEN
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_OPEN
#elif CONFIG_ESP_WIFI_AUTH_WEP
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WEP
#elif CONFIG_ESP_WIFI_AUTH_WPA_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA2_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA2_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA_WPA2_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA_WPA2_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA3_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA3_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA2_WPA3_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA2_WPA3_PSK
#elif CONFIG_ESP_WIFI_AUTH_WAPI_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WAPI_PSK
#endif

/* FreeRTOS event group to signal when we are connected*/
static EventGroupHandle_t s_wifi_event_group;

/* The event group allows multiple bits for each event, but we only care about two events:
 * - we are connected to the AP with an IP
 * - we failed to connect after the maximum amount of retries */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static int s_retry_num = 0;



/*
 * @brief Event handler registered to receive MQTT events
 *
 *  This function is called by the MQTT client event loop.
 *
 * @param handler_args user data registered to the event.
 * @param base Event base for the handler(always MQTT Base in this example).
 * @param event_id The id for the received event.
 * @param event_data The data for the event, esp_mqtt_event_handle_t.
 */



static void event_handler(void* arg, esp_event_base_t event_base,
                                int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < EXAMPLE_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG,"connect to the AP fail");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());

    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
//            .ssid = &ESP_WIFI_SSID,
//            .password = &ESP_WIFI_PASS[0],
            /* Authmode threshold resets to WPA2 as default if password matches WPA2 standards (pasword len => 8).
             * If you want to connect the device to deprecated WEP/WPA networks, Please set the threshold value
             * to WIFI_AUTH_WEP/WIFI_AUTH_WPA_PSK and set the password with length and format matching to
             * WIFI_AUTH_WEP/WIFI_AUTH_WPA_PSK standards.
             */
            .threshold.authmode = ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD,
            .sae_pwe_h2e = ESP_WIFI_SAE_MODE,
            .sae_h2e_identifier = EXAMPLE_H2E_IDENTIFIER,
        },
    };   

    
    memcpy(wifi_config.sta.ssid, ESP_WIFI_SSID, size_ssid[0]);
    memcpy(wifi_config.sta.password, ESP_WIFI_PASS, size_pwd[0]);
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA) );
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config) );
    ESP_ERROR_CHECK(esp_wifi_start() );

    ESP_LOGI(TAG, "wifi_init_sta finished.");

    /* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
     * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE,
            pdFALSE,
            portMAX_DELAY);

    /* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
     * happened. */
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "connected to ap SSID:%s password:%s",
                 ESP_WIFI_SSID, ESP_WIFI_PASS);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s, password:%s",
                 ESP_WIFI_SSID, ESP_WIFI_PASS);
    } else {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
    }
}


#define CONFIG_EXAMPLE_EXTENDED_ADV 1
#define DEFAULT_CONN_ITVL_MIN    0x30     // 60ms
#define DEFAULT_CONN_ITVL_MAX    0x50     // 80ms
#define DEFAULT_CONN_LATENCY     0
#define DEFAULT_CONN_SUP_TIMEOUT 0x1F4    // 500ms

static int ble_spp_server_gap_event(struct ble_gap_event *event, void *arg);
static uint8_t own_addr_type;
int gatt_svr_register(void);
QueueHandle_t spp_common_uart_queue = NULL;
static bool conn_handle_subs[CONFIG_BT_NIMBLE_MAX_CONNECTIONS + 1];
static uint16_t ble_spp_svc_gatt_read_val_handle;

void ble_store_config_init(void);

/**
 * Logs information about a connection to the console.
 */
static void
ble_spp_server_print_conn_desc(struct ble_gap_conn_desc *desc)
{
    MODLOG_DFLT(INFO, "handle=%d our_ota_addr_type=%d our_ota_addr=",
                desc->conn_handle, desc->our_ota_addr.type);
    print_addr(desc->our_ota_addr.val);
    MODLOG_DFLT(INFO, " our_id_addr_type=%d our_id_addr=",
                desc->our_id_addr.type);
    print_addr(desc->our_id_addr.val);
    MODLOG_DFLT(INFO, " peer_ota_addr_type=%d peer_ota_addr=",
                desc->peer_ota_addr.type);
    print_addr(desc->peer_ota_addr.val);
    MODLOG_DFLT(INFO, " peer_id_addr_type=%d peer_id_addr=",
                desc->peer_id_addr.type);
    print_addr(desc->peer_id_addr.val);
    MODLOG_DFLT(INFO, " conn_itvl=%d conn_latency=%d supervision_timeout=%d "
                "encrypted=%d authenticated=%d bonded=%d\n",
                desc->conn_itvl, desc->conn_latency,
                desc->supervision_timeout,
                desc->sec_state.encrypted,
                desc->sec_state.authenticated,
                desc->sec_state.bonded);
}

static void task1(void* arg)
{
	 while(1)
	{	
		//printf("mod = %d \n",mod);
		switch (mod)
		{
			case 0:
			_default();		
			break;
			
			case 1:
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();		
			break;
			
			case 2:
			
			break;
			
			case 3:
			
			break;
		}		

	}	    
		vTaskDelete(NULL);
}

void parser(char * input,uint8_t len)
{	
	if(xTaskHandle != NULL)
    {	
        vTaskDelete(xTaskHandle);
    }
	printf("PARSER_IN=%s\n",input);
	uint16_t count=0;	
	sscanf( (char *)input, "%d %hd", &mod, &count);
	printf("LED count %d: MOD:%d\n",count,mod);
	char *start = strchr( (char *)input, '{');   // Находим начало фигурных скобок
	
	switch (mod)
	{
		case 0:
		
		break;
		
		case 1:		 
	    if (start) {
	        start++; // Переход к первому элементу после '{'
	        char *end = strchr(start, '}'); // Поиск закрывающей скобки
	        
	        if (end) {
	            *end = '\0'; // Заменяем '}' на конец строки
	            char *token = strtok(start, ",");
	            int index = 0;
	            
	            // Чтение чисел и заполнение структур
	            while (token != NULL && index < count * 4) {
	                if (index % 4 == 0) {
	                    leds[index / 4].num = (uint16_t)atoi(token); // Номер диода
	                } else if (index % 4 == 1) {
	                    leds[index / 4].r = (uint8_t)atoi(token); // Красный цвет
	                } else if (index % 4 == 2) {
	                    leds[index / 4].g = (uint8_t)atoi(token); // Зеленый цвет
	                } else if (index % 4 == 3) {
	                    leds[index / 4].b = (uint8_t)atoi(token); // Синий цвет
	                }
	                token = strtok(NULL, ",");
	                index++;
	            }
	        }
	    }
		
		for(int i=0;i<count;i++)
		{
			printf("LED index %d %d/%d/%d \n",i,leds[i].r,leds[i].g,leds[i].b);
		}		

		break;
		
		case 2:
		
		break;
		
		case 3:
		
		break;
		
		case 4:
		
		break;
		
		case 5:
		
		break;
		
		case 11:
		
		if (start) {
        start++;
        char *end = strchr(start, '}');
        
        if (end) {
            *end = '\0';
            char *token = strtok(start, ",");
            int index = 0;
            
            char fields[2][32] = {0};
            char trimmed_fields[2][32] = {0};
            uint8_t original_lengths[2] = {0};
            uint8_t trimmed_lengths[2] = {0};
            
            while (token != NULL && index < 2) {
                // Сохраняем оригинальную строку
                strncpy(fields[index], token, sizeof(fields[index]) - 1);
                original_lengths[index] = strlen(fields[index]);
                
                // Создаем обрезанную версию
                char *trimmed = token;
                while (*trimmed == ' ') trimmed++;
                char *temp = trimmed + strlen(trimmed) - 1;
                while (temp > trimmed && *temp == ' ') {
                    *temp = '\0';
                    temp--;
                }
                
                strncpy(trimmed_fields[index], trimmed, sizeof(trimmed_fields[index]) - 1);
                trimmed_lengths[index] = strlen(trimmed_fields[index]);
                
                token = strtok(NULL, ",");
                index++;
            }
            
            // Вывод подробной информации
            printf("Parsed %d fields:\n", index);
            for (int i = 0; i < index; i++) {
                printf("Field %d:\n", i + 1);
                printf("  Original: '%s' (length: %zu)\n", fields[i], original_lengths[i]);
                printf("  Trimmed:  '%s' (length: %zu)\n", trimmed_fields[i], trimmed_lengths[i]);
            }
            
            W25Q128_eraseSector(&dev, 1, true);    
	        W25Q128_pageWrite(&dev, 1, 0, &trimmed_lengths[0],1);   		
			W25Q128_pageWrite(&dev, 1, 1, &trimmed_lengths[1],1);   
			W25Q128_pageWrite(&dev, 1, 2, &trimmed_fields[0],trimmed_lengths[0]);   
			W25Q128_pageWrite(&dev, 1, 102, &trimmed_fields[1],trimmed_lengths[1]);  
        }
    }
		esp_restart();
		break;
		

	}
	xTaskCreate(task1, "task1", 2048, NULL, 5, &xTaskHandle);   
}

/**
 * Enables advertising with the following parameters:
 *     o General discoverable mode.
 *     o Undirected connectable mode.
 */
static void
ble_spp_server_advertise(void)
{
    struct ble_gap_adv_params adv_params;
    struct ble_hs_adv_fields fields;
    const char *name;
    int rc;

    /**
     *  Set the advertisement data included in our advertisements:
     *     o Flags (indicates advertisement type and other general info).
     *     o Advertising tx power.
     *     o Device name.
     *     o 16-bit service UUIDs (alert notifications).
     */

    memset(&fields, 0, sizeof fields);

    /* Advertise two flags:
     *     o Discoverability in forthcoming advertisement (general)
     *     o BLE-only (BR/EDR unsupported).
     */
    fields.flags = BLE_HS_ADV_F_DISC_GEN |
                   BLE_HS_ADV_F_BREDR_UNSUP;

    /* Indicate that the TX power level field should be included; have the
     * stack fill this value automatically.  This is done by assigning the
     * special value BLE_HS_ADV_TX_PWR_LVL_AUTO.
     */
    fields.tx_pwr_lvl_is_present = 1;
    fields.tx_pwr_lvl = BLE_HS_ADV_TX_PWR_LVL_AUTO;

    name = ble_svc_gap_device_name();
    fields.name = (uint8_t *)name;
    fields.name_len = strlen(name);
    fields.name_is_complete = 1;

    fields.uuids16 = (ble_uuid16_t[]) {
        BLE_UUID16_INIT(BLE_SVC_SPP_UUID16)
    };
    fields.num_uuids16 = 1;
    fields.uuids16_is_complete = 1;

    rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        MODLOG_DFLT(ERROR, "error setting advertisement data; rc=%d\n", rc);
        return;
    }

    /* Begin advertising. */
    memset(&adv_params, 0, sizeof adv_params);
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    rc = ble_gap_adv_start(own_addr_type, NULL, BLE_HS_FOREVER,
                           &adv_params, ble_spp_server_gap_event, NULL);
    if (rc != 0) {
        MODLOG_DFLT(ERROR, "error enabling advertisement; rc=%d\n", rc);
        return;
    }
}




/**
 * The nimble host executes this callback when a GAP event occurs.  The
 * application associates a GAP event callback with each connection that forms.
 * ble_spp_server uses the same callback for all connections.
 *
 * @param event                 The type of event being signalled.
 * @param ctxt                  Various information pertaining to the event.
 * @param arg                   Application-specified argument; unused by
 *                                  ble_spp_server.
 *
 * @return                      0 if the application successfully handled the
 *                                  event; nonzero on failure.  The semantics
 *                                  of the return code is specific to the
 *                                  particular GAP event being signalled.
 */
static int
ble_spp_server_gap_event(struct ble_gap_event *event, void *arg)
{
    struct ble_gap_conn_desc desc;
    int rc;

    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
    if (event->connect.status == 0) {
        // Успешное соединение
        rc = ble_gap_conn_find(event->connect.conn_handle, &desc);
        assert(rc == 0);
        ble_spp_server_print_conn_desc(&desc);
        
        // Обновите параметры соединения
        struct ble_gap_upd_params params;
        memset(&params, 0, sizeof(params));
        params.itvl_min = DEFAULT_CONN_ITVL_MIN;
        params.itvl_max = DEFAULT_CONN_ITVL_MAX;
        params.latency = DEFAULT_CONN_LATENCY;
        params.supervision_timeout = DEFAULT_CONN_SUP_TIMEOUT;
        params.min_ce_len = BLE_GAP_INITIAL_CONN_MIN_CE_LEN;
        params.max_ce_len = BLE_GAP_INITIAL_CONN_MAX_CE_LEN;
        
        rc = ble_gap_update_params(event->connect.conn_handle, &params);
        if (rc != 0) {
            MODLOG_DFLT(ERROR, "Failed to update connection parameters; rc=%d\n", rc);
        }
    } else {
        MODLOG_DFLT(ERROR, "Connection failed; status=%d\n", event->connect.status);
    }
    
    if (event->connect.status != 0 || CONFIG_BT_NIMBLE_MAX_CONNECTIONS > 1) {
        // Добавьте задержку перед возобновлением рекламы
        vTaskDelay(pdMS_TO_TICKS(100));
        ble_spp_server_advertise();
    }
    return 0;

   case BLE_GAP_EVENT_DISCONNECT:
    MODLOG_DFLT(INFO, "disconnect; reason=%d ", event->disconnect.reason);
    ble_spp_server_print_conn_desc(&event->disconnect.conn);
    MODLOG_DFLT(INFO, "\n");

    conn_handle_subs[event->disconnect.conn.conn_handle] = false;

    // Добавьте задержку перед возобновлением рекламы
    vTaskDelay(pdMS_TO_TICKS(100));
    ble_spp_server_advertise();
    return 0;

    case BLE_GAP_EVENT_CONN_UPDATE:
        /* The central has updated the connection parameters. */
        MODLOG_DFLT(INFO, "connection updated; status=%d ",
                    event->conn_update.status);
        rc = ble_gap_conn_find(event->conn_update.conn_handle, &desc);
        assert(rc == 0);
        ble_spp_server_print_conn_desc(&desc);
        MODLOG_DFLT(INFO, "\n");
        return 0;

    case BLE_GAP_EVENT_ADV_COMPLETE:
        MODLOG_DFLT(INFO, "advertise complete; reason=%d",
                    event->adv_complete.reason);
        ble_spp_server_advertise();
        return 0;

    case BLE_GAP_EVENT_MTU:
        MODLOG_DFLT(INFO, "mtu update event; conn_handle=%d cid=%d mtu=%d\n",
                    event->mtu.conn_handle,
                    event->mtu.channel_id,
                    event->mtu.value);
        return 0;

    case BLE_GAP_EVENT_SUBSCRIBE:
        MODLOG_DFLT(INFO, "subscribe event; conn_handle=%d attr_handle=%d "
                    "reason=%d prevn=%d curn=%d previ=%d curi=%d\n",
                    event->subscribe.conn_handle,
                    event->subscribe.attr_handle,
                    event->subscribe.reason,
                    event->subscribe.prev_notify,
                    event->subscribe.cur_notify,
                    event->subscribe.prev_indicate,
                    event->subscribe.cur_indicate);
        conn_handle_subs[event->subscribe.conn_handle] = true;
        return 0;

    default:
        return 0;
    }
}

static void
ble_spp_server_on_reset(int reason)
{
    MODLOG_DFLT(ERROR, "Resetting state; reason=%d\n", reason);
}

static void
ble_spp_server_on_sync(void)
{
    int rc;

    rc = ble_hs_util_ensure_addr(0);
    assert(rc == 0);

    /* Figure out address to use while advertising (no privacy for now) */
    rc = ble_hs_id_infer_auto(0, &own_addr_type);
    if (rc != 0) {
        MODLOG_DFLT(ERROR, "error determining address type; rc=%d\n", rc);
        return;
    }

    /* Printing ADDR */
    uint8_t addr_val[6] = {0};
    rc = ble_hs_id_copy_addr(own_addr_type, addr_val, NULL);

    MODLOG_DFLT(INFO, "Device Address: ");
    print_addr(addr_val);
    MODLOG_DFLT(INFO, "\n");
    /* Begin advertising. */
    ble_spp_server_advertise();
}

void ble_spp_server_host_task(void *param)
{
    MODLOG_DFLT(INFO, "BLE Host Task Started");
    /* This function will return only when nimble_port_stop() is executed */
    nimble_port_run();

    nimble_port_freertos_deinit();
}

/* Callback function for custom service */
static int  ble_svc_gatt_handler(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    switch (ctxt->op) {
    case BLE_GATT_ACCESS_OP_READ_CHR:
        MODLOG_DFLT(INFO, "Callback for read");
        break;

     case BLE_GATT_ACCESS_OP_WRITE_CHR:
        MODLOG_DFLT(INFO, "Data received in write event, conn_handle = %x, attr_handle = %x", 
                   conn_handle, attr_handle);
        
        // Получение данных из запроса записи
        if (ctxt->om != NULL) {
            // Вывести длину полученных данных
            MODLOG_DFLT(INFO, "Data length: %d bytes", OS_MBUF_PKTLEN(ctxt->om));
            
            // Вывести содержимое полученных данных в hex
            MODLOG_DFLT(INFO, "Data received (hex):");
            for (int i = 0; i < OS_MBUF_PKTLEN(ctxt->om); i++) {
                printf("%c", ctxt->om->om_data[i]);
            }
            
            printf("\n");
            
            const char *response_str = "I recived: ";                      
		    struct os_mbuf *om = ble_hs_mbuf_from_flat(response_str, strlen(response_str));
		    if (!om) {
		        MODLOG_DFLT(ERROR, "Failed to create mbuf for reply");
		        return BLE_ATT_ERR_INSUFFICIENT_RES;
		    }
		
		    // Добавляем полученные данные в ответ
		    os_mbuf_append(om, ctxt->om->om_data,  OS_MBUF_PKTLEN(ctxt->om));
		    os_mbuf_append(om, "\n",  strlen("\n"));
		
		    // Отправляем ответ (если характеристика поддерживает уведомления)
		    int rc = ble_gattc_notify_custom(conn_handle, attr_handle, om);		    
		    
		    uint8_t size = OS_MBUF_PKTLEN(ctxt->om);
		  //  parser((char *)ctxt->om->om_data, size);
		  
		  	uint8_t *input2 = malloc((size) * sizeof(uint8_t));   
		  	memcpy(&input2[0], ctxt->om->om_data, size);
		  	sscanf( (char *)input2, "%d ", &mod);
		  	printf("MOD = %d\n",mod);
		    free(input2);
		    
		    if(mod<=10)
		    {
			uint8_t *input1 = malloc((size+1) * sizeof(uint8_t));   
			memcpy(&input1[1], ctxt->om->om_data, size);
			input1[0]=size;		    
			W25Q128_eraseSector(&dev, 0, true);   	
			//vTaskDelay(400 / portTICK_PERIOD_MS);	
			printf("size = %d\n",W25Q128_pageWrite(&dev, 0, 0, input1,size+1));
			free(input1);
			}

			parser((char *)ctxt->om->om_data, OS_MBUF_PKTLEN(ctxt->om));			
						    
		    
		    if (rc != 0) {
		        MODLOG_DFLT(ERROR, "Failed to send reply: %d", rc);
		        os_mbuf_free_chain(om);
		    }	  
        }
        break;

    default:
        MODLOG_DFLT(INFO, "\nDefault Callback");
        break;
    }
    return 0;
}

/* Define new custom service */
static const struct ble_gatt_svc_def new_ble_svc_gatt_defs[] = {
    {
        /*** Service: SPP */
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = BLE_UUID16_DECLARE(BLE_SVC_SPP_UUID16),
        .characteristics = (struct ble_gatt_chr_def[])
        { {
                /* Support SPP service */
                .uuid = BLE_UUID16_DECLARE(BLE_SVC_SPP_CHR_UUID16),
                .access_cb = ble_svc_gatt_handler,
                .val_handle = &ble_spp_svc_gatt_read_val_handle,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_NOTIFY,
            }, {
                0, /* No more characteristics */
            }
        },
    },
    {
        0, /* No more services. */
    },
};

static void
gatt_svr_register_cb(struct ble_gatt_register_ctxt *ctxt, void *arg)
{
    char buf[BLE_UUID_STR_LEN];

    switch (ctxt->op) {
    case BLE_GATT_REGISTER_OP_SVC:
        MODLOG_DFLT(DEBUG, "registered service %s with handle=%d\n",
                    ble_uuid_to_str(ctxt->svc.svc_def->uuid, buf),
                    ctxt->svc.handle);
        break;

    case BLE_GATT_REGISTER_OP_CHR:
        MODLOG_DFLT(DEBUG, "registering characteristic %s with "
                    "def_handle=%d val_handle=%d\n",
                    ble_uuid_to_str(ctxt->chr.chr_def->uuid, buf),
                    ctxt->chr.def_handle,
                    ctxt->chr.val_handle);
        break;

    case BLE_GATT_REGISTER_OP_DSC:
        MODLOG_DFLT(DEBUG, "registering descriptor %s with handle=%d\n",
                    ble_uuid_to_str(ctxt->dsc.dsc_def->uuid, buf),
                    ctxt->dsc.handle);
        break;

    default:
        assert(0);
        break;
    }
}

int gatt_svr_init(void)
{
    int rc = 0;
    ble_svc_gap_init();
    ble_svc_gatt_init();

    rc = ble_gatts_count_cfg(new_ble_svc_gatt_defs);

    if (rc != 0) {
        return rc;
    }

    rc = ble_gatts_add_svcs(new_ble_svc_gatt_defs);
    if (rc != 0) {
        return rc;
    }

    return 0;
}


void ble_server_uart_task(void *pvParameters)
{
    MODLOG_DFLT(INFO, "BLE server UART_task started\n");
    uart_event_t event;
    int rc = 0;
    for (;;) {
        //Waiting for UART event.
        if (xQueueReceive(spp_common_uart_queue, (void * )&event, (TickType_t)portMAX_DELAY))            {
            switch (event.type) {
            //Event of UART receving data
            case UART_DATA:
                if (event.size) {
                    uint8_t *ntf;
                    ntf = (uint8_t *)malloc(sizeof(uint8_t) * event.size);
                    memset(ntf, 0x00, event.size);
                    uart_read_bytes(UART_NUM_0, ntf, event.size, portMAX_DELAY);

                    for (int i = 0; i <= CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++) {
                        /* Check if client has subscribed to notifications */
                        if (conn_handle_subs[i]) {
                            struct os_mbuf *txom;
                            txom = ble_hs_mbuf_from_flat(ntf, event.size);
                            rc = ble_gatts_notify_custom(i, ble_spp_svc_gatt_read_val_handle,
                                                         txom);
                            if (rc == 0) {
                                MODLOG_DFLT(INFO, "Notification sent successfully");
                            } else {
                                MODLOG_DFLT(INFO, "Error in sending notification rc = %d", rc);
                            }
                        }
                    }

		    free(ntf);
                }
                break;
            default:
                break;
            }
        }
    }
    vTaskDelete(NULL);
}
static void ble_spp_uart_init(void)
{
    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_RTS,
        .rx_flow_ctrl_thresh = 122,
        .source_clk = UART_SCLK_DEFAULT,
    };
    //Install UART driver, and get the queue.
    uart_driver_install(UART_NUM_0, 4096, 8192, 10, &spp_common_uart_queue, 0);
    //Set UART parameters
    uart_param_config(UART_NUM_0, &uart_config);
    //Set UART pins
    uart_set_pin(UART_NUM_0, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    xTaskCreate(ble_server_uart_task, "uTask", 4096, (void *)UART_NUM_0, 8, NULL);
}




void
app_main(void)
{
	
	
	
    int rc;

		 // MAC-адрес состоит из 6 байт
    // Получаем MAC-адрес Bluetooth
    esp_read_mac(mac, ESP_MAC_BT);
     // 6 байт * 2 символа + 5 разделителей + 1 нулевой символ    
    sprintf(mac_str, "%02X:%02X:%02X:%02X:%02X:%02X", 
            mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);    
    printf("MAC-adress: %s\n", mac_str);

    /* Initialize NVS — it is used to store PHY calibration data */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    W25Q128_init(&dev);
	initSPIws2812();	
	

	W25Q128_read(&dev, 0x1000, size_ssid, 1);
    W25Q128_read(&dev, 0x1001, size_pwd, 1);
	W25Q128_read(&dev, 0x1002, ESP_WIFI_SSID, size_ssid[0]);
	W25Q128_read(&dev, 0x1002+100, ESP_WIFI_PASS,size_pwd[0]);
	printf("r_ssid[%d]=%s\n",size_ssid[0],ESP_WIFI_SSID);
	printf("r_pwd[%d]=%s\n",size_pwd[0],ESP_WIFI_PASS);
	
	wifi_init_sta();	
	//mqtt_app_start();

    ret = nimble_port_init();
    if (ret != ESP_OK) {
        MODLOG_DFLT(ERROR, "Failed to init nimble %d \n", ret);
        return;
    }

    /* Initialize connection_handle array */
    for (int i = 0; i <= CONFIG_BT_NIMBLE_MAX_CONNECTIONS; i++) {
        conn_handle_subs[i] = false;
    }

    /* Initialize uart driver and start uart task */
    ble_spp_uart_init();

    /* Initialize the NimBLE host configuration. */
    ble_hs_cfg.reset_cb = ble_spp_server_on_reset;
    ble_hs_cfg.sync_cb = ble_spp_server_on_sync;
    ble_hs_cfg.gatts_register_cb = gatt_svr_register_cb;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;

    ble_hs_cfg.sm_io_cap = CONFIG_EXAMPLE_IO_TYPE;
#ifdef CONFIG_EXAMPLE_BONDING
    ble_hs_cfg.sm_bonding = 1;
#endif
#ifdef CONFIG_EXAMPLE_MITM
    ble_hs_cfg.sm_mitm = 1;
#endif
#ifdef CONFIG_EXAMPLE_USE_SC
    ble_hs_cfg.sm_sc = 1;
#else
    ble_hs_cfg.sm_sc = 0;
#endif
#ifdef CONFIG_EXAMPLE_BONDING
    ble_hs_cfg.sm_our_key_dist = 1;
    ble_hs_cfg.sm_their_key_dist = 1;
#endif

    /* Register custom service */
    rc = gatt_svr_init();
    assert(rc == 0);

    /* Set the default device name. */
    rc = ble_svc_gap_device_name_set("RGB-dev-Dimon");
    assert(rc == 0);

    /* XXX Need to have template for store */
    ble_store_config_init();

    nimble_port_freertos_init(ble_spp_server_host_task);
    

	///////////////////////////////////////////////////////////
	CRGB c = {.r=0,.g=255,.b=0};
	leds[0] = c;
	fillBuffer((uint32_t *)leds,1);	
	led_strip_update();
	vTaskDelay(500 / portTICK_PERIOD_MS);
	
	c.r=0;
	c.g=0;
	c.b=0;
	leds[0] = c;
	fillBuffer((uint32_t *)leds,1);	
	led_strip_update();	
    ///////////////////////////////////////////////////////////

    uint8_t size[1]={0}; 
    	vTaskDelay(100 / portTICK_PERIOD_MS);
    W25Q128_read(&dev, 0, size,1);
	uint8_t *ptr = malloc(size[0] * sizeof(uint8_t));
		vTaskDelay(100 / portTICK_PERIOD_MS);
	
	ESP_LOGI(TAG, "rbuff[%d %d]=%s", size[0],W25Q128_read(&dev, 1, ptr,size[0]), (char *)ptr);		
	parser((char *)ptr, size[0]);
	free(ptr);     
	

             
	return;
}
