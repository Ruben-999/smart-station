/*
 * vl53l0x.h
 *
 *  Driver minimo para o sensor ToF VL53L0X (I2C, no mesmo barramento do AHT10).
 *  Baseado na sequencia de inicializacao da API ST / biblioteca Pololu.
 *
 *  Created on: 2026
 *      Author: Ruben
 */

#ifndef VL53L0X_H_
#define VL53L0X_H_

#include "DAVE.h"
#include <stdbool.h>

// Endereco I2C (convencao do projeto: 7-bit deslocado <<1, igual ao AHT10)
#define VL53L0X_ADDR        (0x29 << 1)

// Valor devolvido quando a leitura e invalida / timeout
#define VL53L0X_INVALID     0xFFFF

// Inicializa o sensor e arranca o modo de medicao continua.
// Devolve true se o sensor respondeu e inicializou com sucesso.
bool VL53L0X_Init(void);

// --- Leitura BLOQUEANTE (util para teste isolado por UART) ---
// Espera ate haver uma medicao pronta e devolve a distancia em mm.
uint16_t VL53L0X_ReadRange_mm(void);

// --- Leitura NAO-BLOQUEANTE (util no loop do jogo) ---
// Devolve true se houver uma nova medicao disponivel.
bool VL53L0X_RangeReady(void);
// Le a distancia (mm) e limpa a flag. Chamar apenas quando RangeReady() == true.
uint16_t VL53L0X_GetRange_mm(void);

#endif /* VL53L0X_H_ */
