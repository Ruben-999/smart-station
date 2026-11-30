/*
 * shift_register.c  -  Driver bit-bang para 4x 74HC595 em cascata.
 *
 *  Derivacao da ordem: a 1a byte deslocada acaba no ultimo chip da cadeia.
 *  Para ter c1 no Chip1 (mais perto do MCU) e c4 no Chip4, envia-se c4 primeiro.
 *  Cada byte vai MSB-first -> Qx = bit x do byte (Q0=LSB ... Q7=MSB).
 */

#include "shift_register.h"

// Contador livre de ms (definido em main.c) - usado so pelo padrao de teste.
extern volatile uint32_t system_ms;

// Pausa nao-destrutiva (a interrupcao de 1ms continua a correr -> system_ms avanca).
static void sr_delay_ms(uint32_t ms) {
    uint32_t t0 = system_ms;
    while ((system_ms - t0) < ms) { __NOP(); }
}

// Desloca 1 byte para a cadeia (MSB-first), sem fazer latch.
static void sr_shift_byte(uint8_t b) {
    for (int i = 7; i >= 0; i--) {
        if (b & (1u << i)) DIGITAL_IO_SetOutputHigh(&SR_DATA);
        else               DIGITAL_IO_SetOutputLow(&SR_DATA);
        __NOP(); __NOP();
        DIGITAL_IO_SetOutputHigh(&SR_CLOCK);
        __NOP(); __NOP();
        DIGITAL_IO_SetOutputLow(&SR_CLOCK);
    }
}

static void sr_latch(void) {
    DIGITAL_IO_SetOutputHigh(&SR_LATCH);
    __NOP(); __NOP();
    DIGITAL_IO_SetOutputLow(&SR_LATCH);
}

void ShiftReg_Write(uint8_t c1, uint8_t c2, uint8_t c3, uint8_t c4) {
    sr_shift_byte(c4);   // chip4 (mais longe do MCU)
    sr_shift_byte(c3);
    sr_shift_byte(c2);
    sr_shift_byte(c1);   // chip1 (mais perto do MCU)
    sr_latch();
}

void ShiftReg_Init(void) {
    DIGITAL_IO_SetOutputLow(&SR_DATA);
    DIGITAL_IO_SetOutputLow(&SR_CLOCK);
    DIGITAL_IO_SetOutputLow(&SR_LATCH);
    ShiftReg_Write(0, 0, 0, 0);   // tudo apagado
}

void ShiftReg_Test(void) {
    // 1) Walking bit por todos os 32 outputs (chip1..chip4, Q0..Q7).
    //    Permite confirmar a ordem dos chips e o mapeamento de cada Qx.
    for (int chip = 0; chip < 4; chip++) {
        for (int bit = 0; bit < 8; bit++) {
            uint8_t b[4] = { 0, 0, 0, 0 };
            b[chip] = (uint8_t)(1u << bit);
            ShiftReg_Write(b[0], b[1], b[2], b[3]);
            sr_delay_ms(120);
        }
    }
    // 2) Todos ON (LEDs todos + "88" no duplo + "8" no single).
    ShiftReg_Write(0xFF, 0xFF, 0xFF, 0xFF);
    sr_delay_ms(700);
    // 3) Limpa.
    ShiftReg_Write(0, 0, 0, 0);
}
