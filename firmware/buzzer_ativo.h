/*
 * buzzer_ativo.h  -  Buzzer ATIVO (alarme) num pino digital (DIGITAL_IO).
 *
 *  App DAVE necessaria: DIGITAL_IO (Output Push-Pull, nivel Low) -> nome "BUZZER_ATIVO".
 *  Alarme nao-bloqueante: o padrao ON/OFF avanca no tick de 1ms (estilo sensor de estacionamento).
 */

#ifndef BUZZER_ATIVO_H_
#define BUZZER_ATIVO_H_

#include "DAVE.h"

void BuzzerAtivo_Init(void);
void BuzzerAtivo_Tick_1ms(void);                          // CHAMAR no tick de 1ms
void BuzzerAtivo_SetAlarm(uint16_t on_ms, uint16_t off_ms); // (0,0)=silencio; off_ms=0 & on_ms>0 => som continuo

#endif /* BUZZER_ATIVO_H_ */
