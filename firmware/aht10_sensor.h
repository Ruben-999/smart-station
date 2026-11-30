#ifndef AHT10_SENSOR_H_
#define AHT10_SENSOR_H_

#include "DAVE.h"

#define AHT10_ADDR (0x38 << 1)


extern volatile float temperatura_c;
extern volatile float humidade_rh;

void AHT10_Init(void);
void AHT10_Pedir_Medicao(void);
void AHT10_Ler_Dados(void);

#endif /* AHT10_SENSOR_H_ */
