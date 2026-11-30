#include "rtc_timer.h"


volatile struct Timer_struct relogio = {0, 0, 0, 0};

void RTC_Atualizar(void) {
    relogio.seconds++;
    if(relogio.seconds == 60) {
        relogio.minutes++;
        relogio.seconds = 0;
        if(relogio.minutes == 60) {
            relogio.hours++;
            relogio.minutes = 0;
            if(relogio.hours == 24) {
                relogio.days++;
                relogio.hours = 0;
            }
        }
    }
}

void RTC_Reset(void) {
    relogio.days = 0;
    relogio.hours = 0;
    relogio.minutes = 0;
    relogio.seconds = 0;
}
