#ifndef NRF_H
#define NRF_H

#include <stdint.h>
#include <stdbool.h>

// === НАСТРОЙКА ПИНОВ ===
#define NRF_PIN_CE   4
#define NRF_PIN_CSN  5
#define NRF_PIN_SCK  18
#define NRF_PIN_MOSI 23
#define NRF_PIN_MISO 19
#define NRF_SPI_HOST SPI3_HOST

// 1. Запуск модуля (указываем начальный канал 0..125 и размер пакета 1..32 байта)
void nrf_init(uint8_t channel, uint8_t payload_size);

// 2. Сменить канал вещания/приёма прямо во время работы (0..125)
void nrf_set_channel(uint8_t channel);

// 3. Включить режим ПЕРЕДАТЧИКА (вещание)
void nrf_mode_tx(void);

// 4. Включить режим ПРИЁМНИКА (прослушка канала)
void nrf_mode_rx(void);

// 5. Выбросить пакет в эфир на текущий канал (без ожидания ответа)
void nrf_send(const void *data, uint8_t len);

// 6. Проверить, поймал ли приёмник пакет на текущем канале
bool nrf_available(void);

// 7. Прочитать пойманный пакет
void nrf_read(void *data, uint8_t len);

#endif
