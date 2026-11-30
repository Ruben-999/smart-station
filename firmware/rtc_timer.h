#ifndef RTC_TIMER_H_
#define RTC_TIMER_H_

#include "DAVE.h"

// A estrutura do timer
struct Timer_struct {
    int seconds;
    int minutes;
    int hours;
    int days;
};

extern volatile struct Timer_struct relogio;


void RTC_Atualizar(void);
void RTC_Reset(void);

#endif /* RTC_TIMER_H_ */
