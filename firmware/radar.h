/*
 * radar.h  -  Camada de aplicacao "Radar / Smart-Home".
 *
 *  Compoe e escreve os 4 bytes dos shift registers a partir de:
 *    - distancia + limiar -> barra de 10 LEDs (degrau fixo 20 mm/LED) [so Modo Medicao]
 *    - contador do rotary -> 7-seg duplo (00..99)
 *  E comanda o buzzer ativo (alarme tipo sensor de estacionamento) na zona de PERIGO.
 *  (O indice do LDR e mostrado no LCD, nao aqui.)
 */

#ifndef RADAR_H_
#define RADAR_H_

#include "DAVE.h"
#include <stdbool.h>

void    Radar_Update(uint16_t dist, uint16_t threshold, int32_t rotary,
                     bool radar_active);
uint8_t Radar_GetLeds(void);     // nº de LEDs acesos (0..10) - para CAN LEDBAR
bool    Radar_GetDanger(void);   // estado de perigo - para CAN LEDBAR

#endif /* RADAR_H_ */
