/*
 * ldr.c  -  Mapeamento linear do LDR para indice 0..9.
 *
 *  Mais luz (ADC maior) -> indice maior. Para inverter o sentido, usar (4095 - raw).
 */

#include "ldr.h"

uint8_t LDR_IndexFromRaw(uint16_t raw) {
    if (raw > 4095) raw = 4095;
    uint8_t idx = (uint8_t)((uint32_t)raw * 10u / 4096u);   // 0..9
    if (idx > 9) idx = 9;
    return idx;
}
