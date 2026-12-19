#pragma once
#include "FreeRTOS.h"
extern "C" BaseType_t xTaskCreate(void (*task)(void*),const char*,std::uint32_t,void*,unsigned,void*);
extern "C" void vTaskDelay(TickType_t);
extern "C" void vTaskDelete(void*);
