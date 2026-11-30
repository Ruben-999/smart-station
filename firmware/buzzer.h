/*
 * buzzer.h
 *
 *  Buzzer PASSIVO controlado por PWM (App DAVE "PWM" -> instancia PWM_0).
 *  Sequenciador de notas nao-bloqueante: as melodias avancam no tick de 1ms.
 *
 *  Created on: 2026
 *      Author: Ruben
 */

#ifndef BUZZER_H_
#define BUZZER_H_

#include "DAVE.h"

void Buzzer_Init(void);                         // garante silencio inicial
void Buzzer_Tick_1ms(void);                     // CHAMAR no tick de 1ms (interrupcao periodica)

void Buzzer_Note(uint16_t freq_hz);             // toca uma frequencia (0 = silencio)
void Buzzer_Beep(void);                         // beep curto (ex: troca de modo)

void Buzzer_PlayStart(void);                    // jingle de inicio de jogo
void Buzzer_PlayGameOver(void);                 // jingle de derrota
void Buzzer_PlayNewPB(void);                    // jingle de novo recorde

#endif /* BUZZER_H_ */
