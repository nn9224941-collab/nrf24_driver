#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nrf.h"
/*
transmit
void app_main(void) {
    // Запускаем на 50-м канале, размер пакета 4 байта
    nrf_init(50, sizeof(int));
    nrf_mode_tx();

    int data_50 = 111;
    int data_100 = 222;

    while (1) {
        // Вещаем на 50-й канал
        nrf_set_channel(50);
        nrf_send(&data_50, sizeof(data_50));

        // Переключаемся и вещаем на 100-й канал
        nrf_set_channel(100);
        nrf_send(&data_100, sizeof(data_100));

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

recive

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nrf.h"

void app_main(void) {
    // 1. Те же самые настройки: 100-й канал и размер пакета 4 байта
    nrf_init(100, sizeof(int));

    // 2. Переводим модуль в режим приёмника (начинаем слушать эфир)
    nrf_mode_rx();

    int received = 0;

    while (1) {
        // 3. Проверяем, прилетел ли новый пакет
        if (nrf_available()) {
            // 4. Забираем принятое число в переменную received
            nrf_read(&received, sizeof(received));
            printf("Поймано с канала 100: %d\n", received);
        }

        vTaskDelay(pdMS_TO_TICKS(10)); // Короткая пауза, чтобы не грузить процессор
    }
}
    