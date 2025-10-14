/*
 * mods.c
 *
 *  Created on: 4 окт. 2025 г.
 *      Author: ilya
 */
 #include "ws2812b.h"
#include <stdint.h>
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
extern int mod;
extern int volatile staramt;
extern CRGB leds[LED_MAX_NBER_LEDS]; //24 led 

void _default()
{
			for(int bright = 0 ; bright < 255; bright++)
			{
				for(int i = 0 ; i < LED_MAX_NBER_LEDS ; i++)
				{
					CRGB c = {.r=bright,.g=bright,.b=bright};
					leds[i] = c;
				}
				
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();				
			}		
			
			for(int bright = 255 ; bright > 0; bright--)
			{
				for(int i = 0 ; i < LED_MAX_NBER_LEDS ; i++)
				{
					CRGB c = {.r=bright,.g=bright,.b=bright};
					leds[i] = c;
				}
				
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();				
			}		
			
			for(int bright = 0 ; bright < 255; bright++)
			{
				for(int i = 0 ; i < LED_MAX_NBER_LEDS ; i++)
				{
					CRGB c = {.r=bright,.g=0,.b=0};
					leds[i] = c;
				}
				
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();
				
			}
			
			for(int bright = 255 ; bright > 0; bright--)
			{
				for(int i = 0 ; i < LED_MAX_NBER_LEDS ; i++)
				{
					CRGB c = {.r=bright,.g=0,.b=0};
					leds[i] = c;
				}
				
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();				
			}	
			
			for(int bright = 0 ; bright < 255; bright++)
			{
				for(int i = 0 ; i < LED_MAX_NBER_LEDS ; i++)
				{
					CRGB c = {.r=0,.g=bright,.b=0};
					leds[i] = c;
				}
				
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();
				
			}
			
			for(int bright = 255 ; bright > 0; bright--)
			{
				for(int i = 0 ; i < LED_MAX_NBER_LEDS ; i++)
				{
					CRGB c = {.r=-0,.g=bright,.b=0};
					leds[i] = c;
				}
				
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();				
			}	
			
			for(int bright = 0 ; bright < 255; bright++)
			{
				for(int i = 0 ; i < LED_MAX_NBER_LEDS ; i++)
				{
					CRGB c = {.r=0,.g=0,.b=bright};
					leds[i] = c;
				}
				
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();				
			}
			
			for(int bright = 255 ; bright > 0; bright--)
			{
				for(int i = 0 ; i < LED_MAX_NBER_LEDS ; i++)
				{
					CRGB c = {.r=0,.g=0,.b=bright};
					leds[i] = c;
				}
				
					fillBuffer((uint32_t *)leds,LED_MAX_NBER_LEDS);
					vTaskDelay(70 / portTICK_PERIOD_MS);
					led_strip_update();				
			}	
}
