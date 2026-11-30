/*
 * medicao.h
 *
 *  Modo Medicao: painel ao vivo no OLED (distancia + barra + temp/hum + presenca)
 *  e no LCD. Inclui o limiar configuravel e a deteccao de presenca/obstaculo.
 *
 *  Created on: 2026
 *      Author: Ruben
 */

#ifndef MEDICAO_H_
#define MEDICAO_H_

#include "DAVE.h"
#include <stdbool.h>

// Limiar de presenca (mm) e estado de presenca (partilhados com comandos e CAN)
extern volatile uint16_t threshold_mm;
extern volatile bool     presenca;

void Medicao_Frame(uint16_t dist_mm);   // chamado pelo dispatcher (throttle interno ~5 FPS)

#endif /* MEDICAO_H_ */
