/*
 * ldr.h  -  Sensor LDR: converte o valor do ADC (0..4095) no indice 0..9.
 *
 *  Leitura do ADC (ADC_MEASUREMENT_Channel_B) feita no main; aqui so o mapeamento.
 */

#ifndef LDR_H_
#define LDR_H_

#include "DAVE.h"

uint8_t LDR_IndexFromRaw(uint16_t raw);   // 0..4095 -> 0..9

#endif /* LDR_H_ */
