#include "nrf.h"
#include <string.h>
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_rom_sys.h"

#define NRF_CMD_R_REG      0x00
#define NRF_CMD_W_REG      0x20
#define NRF_CMD_R_PAYLOAD  0x61
#define NRF_CMD_W_PAYLOAD  0xA0
#define NRF_CMD_FLUSH_TX   0xE1
#define NRF_CMD_FLUSH_RX   0xE2

#define NRF_REG_CONFIG     0x00
#define NRF_REG_EN_AA      0x01
#define NRF_REG_EN_RXADDR  0x02
#define NRF_REG_SETUP_AW   0x03
#define NRF_REG_SETUP_RETR 0x04
#define NRF_REG_RF_CH      0x05
#define NRF_REG_RF_SETUP   0x06
#define NRF_REG_STATUS     0x07
#define NRF_REG_RX_ADDR_P0 0x0A
#define NRF_REG_TX_ADDR    0x10
#define NRF_REG_RX_PW_P0   0x11

static spi_device_handle_t nrf_spi;

static void nrf_spi_xfer(uint8_t *tx, uint8_t *rx, size_t len) {
    spi_transaction_t t = {
        .length = len * 8,
        .tx_buffer = tx,
        .rx_buffer = rx
    };
    gpio_set_level(NRF_PIN_CSN, 0);
    spi_device_transmit(nrf_spi, &t);
    gpio_set_level(NRF_PIN_CSN, 1);
}

static void nrf_write_reg(uint8_t reg, uint8_t val) {
    uint8_t tx[2] = { NRF_CMD_W_REG | reg, val };
    uint8_t rx[2];
    nrf_spi_xfer(tx, rx, 2);
}

static uint8_t nrf_read_reg(uint8_t reg) {
    uint8_t tx[2] = { NRF_CMD_R_REG | reg, 0xFF };
    uint8_t rx[2];
    nrf_spi_xfer(tx, rx, 2);
    return rx[1];
}

static void nrf_write_buf(uint8_t reg, const uint8_t *buf, size_t len) {
    uint8_t tx[6];
    uint8_t rx[6];
    tx[0] = NRF_CMD_W_REG | reg;
    memcpy(&tx[1], buf, len);
    nrf_spi_xfer(tx, rx, len + 1);
}

static void nrf_cmd(uint8_t cmd) {
    uint8_t rx;
    nrf_spi_xfer(&cmd, &rx, 1);
}

// 1. Инициализация в режиме широковещания
void nrf_init(uint8_t channel, uint8_t payload_size) {
    // Общий заводской адрес для всех устройств (3 байта — минимум по железу)
    const uint8_t broadcast_addr[3] = {0xE7, 0xE7, 0xE7};

    gpio_reset_pin(NRF_PIN_CE);
    gpio_set_direction(NRF_PIN_CE, GPIO_MODE_OUTPUT);
    gpio_set_level(NRF_PIN_CE, 0);

    gpio_reset_pin(NRF_PIN_CSN);
    gpio_set_direction(NRF_PIN_CSN, GPIO_MODE_OUTPUT);
    gpio_set_level(NRF_PIN_CSN, 1);

    spi_bus_config_t buscfg = {
        .mosi_io_num = NRF_PIN_MOSI,
        .miso_io_num = NRF_PIN_MISO,
        .sclk_io_num = NRF_PIN_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1
    };
    spi_bus_initialize(NRF_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 4 * 1000 * 1000,
        .mode = 0,
        .spics_io_num = -1,
        .queue_size = 1
    };
    spi_bus_add_device(NRF_SPI_HOST, &devcfg, &nrf_spi);

    vTaskDelay(pdMS_TO_TICKS(100));

    nrf_write_reg(NRF_REG_CONFIG, 0x0C);           // Включаем проверку CRC (2 байта)
    nrf_write_reg(NRF_REG_EN_AA, 0x00);            // ОТКЛЮЧАЕМ ACK (вещание в одну сторону)
    nrf_write_reg(NRF_REG_EN_RXADDR, 0x01);        // Включаем трубу 0
    nrf_write_reg(NRF_REG_SETUP_AW, 0x01);         // Минимальная длина адреса (3 байта)
    nrf_write_reg(NRF_REG_SETUP_RETR, 0x00);       // Отключаем автоповторы
    nrf_write_reg(NRF_REG_RF_CH, channel);         // Устанавливаем канал (0..125)
    nrf_write_reg(NRF_REG_RF_SETUP, 0x00);         // 1 Мбит/с, мин. мощность (0x06 для макс.)
    nrf_write_reg(NRF_REG_RX_PW_P0, payload_size); // Размер пакета

    nrf_write_buf(NRF_REG_TX_ADDR, broadcast_addr, 3);
    nrf_write_buf(NRF_REG_RX_ADDR_P0, broadcast_addr, 3);

    nrf_cmd(NRF_CMD_FLUSH_TX);
    nrf_cmd(NRF_CMD_FLUSH_RX);
    nrf_write_reg(NRF_REG_STATUS, 0x70);
}

// 2. Переключение канала (0..125) на лету
void nrf_set_channel(uint8_t channel) {
    if (channel > 125) channel = 125;
    nrf_write_reg(NRF_REG_RF_CH, channel);
}

// 3. Режим ПЕРЕДАТЧИКА
void nrf_mode_tx(void) {
    gpio_set_level(NRF_PIN_CE, 0);
    nrf_write_reg(NRF_REG_CONFIG, 0x0E);
    esp_rom_delay_us(150);
}

// 4. Режим ПРИЁМНИКА
void nrf_mode_rx(void) {
    nrf_write_reg(NRF_REG_CONFIG, 0x0F);
    gpio_set_level(NRF_PIN_CE, 1);
    esp_rom_delay_us(150);
}

// 5. Отправка пакета в эфир без ожидания ответа
void nrf_send(const void *data, uint8_t len) {
    nrf_mode_tx();
    nrf_cmd(NRF_CMD_FLUSH_TX);
    nrf_write_reg(NRF_REG_STATUS, 0x70);

    uint8_t tx[33] = {0};
    uint8_t rx[33] = {0};
    tx[0] = NRF_CMD_W_PAYLOAD;
    memcpy(&tx[1], data, len);
    nrf_spi_xfer(tx, rx, len + 1);

    gpio_set_level(NRF_PIN_CE, 1);
    esp_rom_delay_us(20);
    gpio_set_level(NRF_PIN_CE, 0);

    // Ждём только факт выхода пакета из антенны (~300 мкс)
    esp_rom_delay_us(400);
    nrf_write_reg(NRF_REG_STATUS, (1 << 5));
}

// 6. Проверка входящих данных
bool nrf_available(void) {
    uint8_t status = nrf_read_reg(NRF_REG_STATUS);
    return (status & (1 << 6)) != 0;
}

// 7. Чтение принятых данных
void nrf_read(void *data, uint8_t len) {
    uint8_t tx[33] = {0};
    uint8_t rx[33] = {0};
    tx[0] = NRF_CMD_R_PAYLOAD;
    nrf_spi_xfer(tx, rx, len + 1);
    memcpy(data, &rx[1], len);
    nrf_write_reg(NRF_REG_STATUS, (1 << 6));
}
