#ifndef __RTOSTASK_H
#define __RTOSTASK_H
extern TaskHandle_t task1_handle;
extern TaskHandle_t task2_handle;
extern TaskHandle_t task3_handle;
extern TaskHandle_t task4_handle;
extern TaskHandle_t task5_handle;

void task1_led(void *pvParameters);
void task2_key(void *pvParameters);
void task3_lcd(void *pvParameters);
void task4_camera(void *pvParameters);
void task5_yolov5(void *pvParameters);

#endif //__RTOSTASK_H


