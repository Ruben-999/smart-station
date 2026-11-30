/*
 * buzzer_ativo.c  -  Sequenciador nao-bloqueante do buzzer ativo (alarme).
 */

#include "buzzer_ativo.h"

static uint16_t alarm_on  = 0;   // ms em ON  (0 => silencio total)
static uint16_t alarm_off = 0;   // ms em OFF (0 com on>0 => som continuo)
static uint16_t timer     = 0;
static bool     estado    = false;

static void set_output(bool on) {
    if (on) DIGITAL_IO_SetOutputHigh(&BUZZER_ATIVO);
    else    DIGITAL_IO_SetOutputLow(&BUZZER_ATIVO);
}

void BuzzerAtivo_Init(void) {
    alarm_on = alarm_off = timer = 0;
    estado = false;
    set_output(false);
}

void BuzzerAtivo_SetAlarm(uint16_t on_ms, uint16_t off_ms) {
    // Se o padrao nao mudou, nao reinicia (mantem o beep continuo/estavel).
    if (on_ms == alarm_on && off_ms == alarm_off) return;

    alarm_on  = on_ms;
    alarm_off = off_ms;

    if (on_ms == 0) {                 // silencio
        estado = false; timer = 0; set_output(false);
    } else {                          // (re)inicia no estado ON
        estado = true;  timer = on_ms; set_output(true);
    }
}

void BuzzerAtivo_Tick_1ms(void) {
    if (alarm_on == 0) return;        // silencio total

    if (alarm_off == 0) {             // som continuo
        if (!estado) { estado = true; set_output(true); }
        return;
    }

    if (timer > 0) { timer--; return; }

    estado = !estado;                 // alterna ON<->OFF
    set_output(estado);
    timer = estado ? alarm_on : alarm_off;
}
