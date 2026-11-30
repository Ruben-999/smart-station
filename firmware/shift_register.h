/*
 * shift_register.h  -  Driver bit-bang para 4x 74HC595 em cascata (daisy-chain).
 *
 *  Apps DAVE necessarias (DIGITAL_IO, Output Push-Pull, nivel inicial Low):
 *    SR_DATA   -> DS   (pino 14 do 1o chip)
 *    SR_CLOCK  -> SHCP (pino 11, partilhado pelos 4 chips)
 *    SR_LATCH  -> STCP (pino 12, partilhado pelos 4 chips)
 *  OE (13)->GND e MR (10)->VCC sao fixos (nao gastam pino do micro).
 *
 *  Mapa de bits (cada Qx = bit x do byte do respetivo chip):
 *    SR1 (c1): Q0..Q7 = barra radar LED1..LED8
 *    SR2 (c2): Q0 = LED9, Q1 = LED10 (Q2..Q7 livres)
 *    SR3 (c3): Q0..Q6 = 7-seg duplo DIG.1 (A..G), Q7 livre
 *    SR4 (c4): Q0..Q6 = 7-seg duplo DIG.2 (A..G), Q7 livre
 */

#ifndef SHIFT_REGISTER_H_
#define SHIFT_REGISTER_H_

#include "DAVE.h"

void ShiftReg_Init(void);
void ShiftReg_Write(uint8_t c1, uint8_t c2, uint8_t c3, uint8_t c4);
void ShiftReg_Test(void);   // padrao de teste (walking) - valida fios e ordem dos chips

#endif /* SHIFT_REGISTER_H_ */
