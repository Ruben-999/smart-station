#ifndef CAN_HANDLER_H_
#define CAN_HANDLER_H_

#include "DAVE.h"

// --- Mapa de IDs por topico (alinhado com o DBC final) ---
#define CAN_ID_AHT10   0x4C1   // Temperatura(4) + Humidade(4)
#define CAN_ID_SENS    0x4C2   // VL53LO: Distancia(2) + Threshold(2) + Presenca(1)
#define CAN_ID_ADC     0x4C3   // ADC potenciometro(2)
#define CAN_ID_ROTARY  0x4C4   // Counter(2) + Passos(2)
#define CAN_ID_GAME    0x4C5   // Score(2) + PB(2) + Dificuldade(1)
#define CAN_ID_COMM    0x4C6   // Modo comunicacao(1): 0=USB, 1=BT
// --- Reservados para a etapa final (shift registers / LDR) ---
#define CAN_ID_LDR     0x4C7   // LDR_Raw(2) + Indice(1): 0..9
#define CAN_ID_LEDBAR  0x4C8   // NumLeds(1): 0..10 + Status(1): 0=SEGURO/1=PERIGO

// ID usado para o comando de ECHO
#define CAN_ID_ECHO 0xB0

void can_transmit(uint16_t id, uint8_t *data, uint8_t length);

// Envios por topico (todos via can_transmit / MO de TX partilhado)
void CAN_Processar_Transmissao(void);                                  // AHT10 (0x4C1)
void CAN_Send_Sens(uint16_t dist, uint16_t th, uint8_t pres);          // 0x4C2 (VL53LO)
void CAN_Send_Adc(uint16_t adc);                                       // 0x4C3
void CAN_Send_Rotary(int32_t counter, uint32_t passos);                // 0x4C4
void CAN_Send_Game(int32_t score, int32_t pb, uint8_t diff);           // 0x4C5
void CAN_Send_Comm(uint8_t mode);                                      // 0x4C6
void CAN_Send_Ldr(uint16_t raw, uint8_t indice);                       // 0x4C7
void CAN_Send_Ledbar(uint8_t numleds, uint8_t status);                 // 0x4C8

void CAN_A_RX(void);

#endif /* CAN_HANDLER_H_ */
