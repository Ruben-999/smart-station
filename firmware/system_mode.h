/*
 * system_mode.h
 *
 *  Orquestrador dos modos principais do sistema:
 *    MODO_MEDICAO  - painel/telemetria (comportamento "normal")
 *    MODO_JOGO     - jogo Flappy ToF
 *
 *  Created on: 2026
 *      Author: Ruben
 */

#ifndef SYSTEM_MODE_H_
#define SYSTEM_MODE_H_

#include "DAVE.h"

typedef enum {
    MODO_MEDICAO = 0,
    MODO_JOGO    = 1
} modo_sistema_t;

extern volatile modo_sistema_t modo_sistema;

void SystemMode_Set(modo_sistema_t novo);   // troca de modo (efeitos: buzzer, splash, reset jogo)
void SystemMode_Frame(void);                // chamado a ~20 FPS pelo main; despacha o frame ativo

#endif /* SYSTEM_MODE_H_ */
