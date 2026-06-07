#ifndef __KEY_H
#define __KEY_H
#include "stm32h7xx_hal.h"

#define KEY_PRESS_LEVEL   0   // 按下时电平（0=低，1=高）
#define KEY_RELEASE_LEVEL 1   // 释放时电平

// 定义四个按键的端口和引脚
#define KEY0_PORT GPIOC
#define KEY0_PIN  GPIO_PIN_0
#define KEY1_PORT GPIOC
#define KEY1_PIN  GPIO_PIN_1
#define KEY2_PORT GPIOC
#define KEY2_PIN  GPIO_PIN_2
#define KEY3_PORT GPIOC
#define KEY3_PIN  GPIO_PIN_3

// 读取指定按键的当前电平

typedef enum {
    KEY_EVENT_NONE,
    KEY_EVENT_PRESS,
    KEY_EVENT_RELEASE,
    KEY_EVENT_LONG_PRESS   // 可选长按
} KeyEvent_t;

typedef struct {
    uint8_t keyId;
    KeyEvent_t event;
} KeyMsg_t;
// 每个按键的状态机
typedef struct {
    uint8_t state;          // 0:释放,1:消抖按下,2:按下,3:消抖释放
    uint8_t debounceCnt;
    uint16_t pressCnt;
} KeyState_t;
void KEY_Init(void);
KeyEvent_t scanOneKey(uint8_t keyId, uint8_t currentLevel);
uint8_t getKeyLevel(uint8_t keyId);
#endif //__KEY_H


