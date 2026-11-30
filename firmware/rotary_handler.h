#ifndef ROTARY_HANDLER_H_
#define ROTARY_HANDLER_H_

#include "DAVE.h"

// Variáveis globais partilhadas
extern volatile int32_t rotary_contador;
extern volatile uint32_t rotary_passos_por_acao;

void Rotary_Processar_1ms(void);

#endif /* ROTARY_HANDLER_H_ */
