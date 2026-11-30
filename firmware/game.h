/*
 * game.h
 *
 *  Jogo "Flappy ToF" - renderizado no OLED SSD1306, controlado pela distancia
 *  do VL53L0X (posicao absoluta). Score/PB ao vivo no LCD. Sinais no buzzer.
 *
 *  Modulo autonomo: recebe a distancia (mm) ja lida pelo chamador e devolve
 *  eventos para o sistema disparar telemetria (CAN) no momento certo.
 *
 *  Created on: 2026
 *      Author: Ruben
 */

#ifndef GAME_H_
#define GAME_H_

#include "DAVE.h"

// Eventos devolvidos por Game_Frame (para o chamador reagir, ex: enviar CAN)
typedef enum {
    GAME_EVT_NONE = 0,
    GAME_EVT_OVER,      // game over (sem recorde)
    GAME_EVT_NEW_PB     // game over com novo Personal Best
} game_event_t;

void Game_Enter(void);                       // reset para o ecra READY (mantem o PB)
game_event_t Game_Frame(uint16_t dist_mm);   // avanca 1 frame (logica + render OLED + LCD)
int32_t Game_GetScore(void);
int32_t Game_GetPB(void);                    // PB da dificuldade ATUAL

// Dificuldade: 0=BRISA (facil), 1=NORMAL, 2=FURACAO (dificil)
void        Game_SetDifficulty(uint8_t level);  // recomeca a ronda no nivel escolhido
uint8_t     Game_GetDifficulty(void);
const char *Game_GetDifficultyName(void);

#endif /* GAME_H_ */
