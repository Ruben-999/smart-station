#include "aht10_sensor.h"

volatile float temperatura_c = 0.0;
volatile float humidade_rh = 0.0;

void AHT10_Init(void) {
    uint8_t cmd_init[3] = {0xE1, 0x08, 0x00};
    I2C_MASTER_Transmit(&I2C_MASTER_0, true, AHT10_ADDR, cmd_init, 3, true);
}

void AHT10_Pedir_Medicao(void) {
    uint8_t cmd_medir[3] = {0xAC, 0x33, 0x00};
    I2C_MASTER_Transmit(&I2C_MASTER_0, true, AHT10_ADDR, cmd_medir, 3, true);
}

void AHT10_Ler_Dados(void) {
    uint8_t rx_buffer[6] = {0};

    if(I2C_MASTER_Receive(&I2C_MASTER_0, true, AHT10_ADDR, rx_buffer, 6, true, true) == I2C_MASTER_STATUS_SUCCESS) {
        if ((rx_buffer[0] & 0x80) == 0) {
            uint32_t hum_raw = ((uint32_t)rx_buffer[1] << 12) | ((uint32_t)rx_buffer[2] << 4) | (rx_buffer[3] >> 4);
            uint32_t temp_raw = (((uint32_t)(rx_buffer[3] & 0x0F)) << 16) | ((uint32_t)rx_buffer[4] << 8) | rx_buffer[5];

            humidade_rh = ((float)hum_raw / 1048576.0f) * 100.0f;
            temperatura_c = ((float)temp_raw / 1048576.0f) * 200.0f - 50.0f;
        }
    }
}
