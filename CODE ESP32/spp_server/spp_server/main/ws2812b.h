/*
 * ws2812b.h
 *
 *  Created on: 25 февр. 2025 г.
 *      Author: ILYA
 */
#include <stdint.h>
#ifndef MAIN_WS2812B_H_
#define MAIN_WS2812B_H_

#define LED_MAX_NBER_LEDS 5
#define LED_DMA_BUFFER_SIZE ((LED_MAX_NBER_LEDS * 16 * (24/4)))+1
#define LED_PIN GPIO_NUM_33

void initSPIws2812();
void led_strip_update();
void fillCol(uint32_t col);
void fillBuffer(uint32_t* bufLed, int Count);
#endif /* MAIN_WS2812B_H_ */
