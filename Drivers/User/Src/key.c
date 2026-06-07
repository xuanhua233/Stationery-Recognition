#include "key.h"
#include "stm32h7xx_hal.h"
#include <stdint.h>
#include <stdbool.h>
#include "main.h"
// 按键配置参数（10ms 调用一次，3次=30ms消抖）
#define DEBOUNCE_TICKS   3
#define LONG_PRESS_TICKS 50   // 500ms长按



static KeyState_t keys[4] = {0};


static uint8_t KeyPinRead(uint8_t keyId) {
    GPIO_TypeDef* port;
    uint16_t pin;
    switch (keyId) {
        case 0: port = KEY0_PORT; pin = KEY0_PIN; break;
        case 1: port = KEY1_PORT; pin = KEY1_PIN; break;
        case 2: port = KEY2_PORT; pin = KEY2_PIN; break;
        case 3: port = KEY3_PORT; pin = KEY3_PIN; break;
        default: return KEY_RELEASE_LEVEL;
    }
    return HAL_GPIO_ReadPin(port, pin);
}
// 读取电平（内部调用底层函数）
uint8_t getKeyLevel(uint8_t keyId) {
    // 调用第一部分实现的 KeyPinRead
    extern uint8_t KeyPinRead(uint8_t keyId);
    return KeyPinRead(keyId);
}
// 扫描单个按键
KeyEvent_t scanOneKey(uint8_t keyId, uint8_t currentLevel) {
    KeyState_t *k = &keys[keyId];
    KeyEvent_t event = KEY_EVENT_NONE;
    switch (k->state) {
        case 0: // 释放状态
            if (currentLevel == KEY_PRESS_LEVEL) {
                k->state = 1;
                k->debounceCnt = 0;
            }
            break;
        case 1: // 消抖按下
            if (currentLevel == KEY_PRESS_LEVEL) {
                k->debounceCnt++;
                if (k->debounceCnt >= DEBOUNCE_TICKS) {
                    k->state = 2;
                    k->pressCnt = 0;
                    event = KEY_EVENT_PRESS;
                }
            } else {
                k->state = 0; // 干扰，回到释放
            }
            break;
        case 2: // 按下状态
            if (currentLevel == KEY_PRESS_LEVEL) {
                k->pressCnt++;
                if (k->pressCnt >= LONG_PRESS_TICKS) {
                    event = KEY_EVENT_LONG_PRESS;
                    k->pressCnt = 0; // 只触发一次
                }
            } else {
                k->state = 3;
                k->debounceCnt = 0;
            }
            break;
        case 3: // 消抖释放
            if (currentLevel == KEY_RELEASE_LEVEL) {
                k->debounceCnt++;
                if (k->debounceCnt >= DEBOUNCE_TICKS) {
                    k->state = 0;
                    event = KEY_EVENT_RELEASE;
                }
            } else {
                k->state = 2; // 又按下，回到按下状态
            }
            break;
    }
    return event;
}
void KEY_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStruct = {0};

	__HAL_RCC_GPIOC_CLK_ENABLE();		// 初始化KEY GPIO时钟	

	GPIO_InitStruct.Pin 		= GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3;					
	GPIO_InitStruct.Mode 	= GPIO_MODE_INPUT;	// 输入模式
	GPIO_InitStruct.Pull 	= GPIO_PULLUP;				// 不上下拉
	GPIO_InitStruct.Speed 	= GPIO_SPEED_FREQ_LOW;	// 低速模式
	HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
}

//// 周期性调用（如每10ms），扫描所有按键并发送事件到队列
//void Key_ScanAndSend(void) {
//    for (uint8_t i = 0; i < 4; i++) {
//        uint8_t level = getKeyLevel(i);
//        KeyEvent_t evt = scanOneKey(i, level);
//        if (evt != KEY_EVENT_NONE) {
//            KeyMsg_t msg;
//            msg.keyId = i;
//            msg.event = evt;
//            // 发送到队列，若队列满则等待 0（不阻塞）
//            xQueueSend(xKeyQueue, &msg, 0);
//        }
//    }
//}

