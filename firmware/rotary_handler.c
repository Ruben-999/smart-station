#include "rotary_handler.h"


volatile int32_t rotary_contador = 0;
volatile uint32_t rotary_passos_por_acao = 1; // Por defeito, 1 rotação = 1 incremento

// Variáveis controlo
static uint8_t ultimo_estado_A = 1; // Assume-se 1 porque estão em Pull-Up
static int32_t passos_acumulados = 0;

// Temporizadores para o efeito "Flash" dos LEDs (em ms)
static uint32_t timer_led_inc = 0;
static uint32_t timer_led_dec = 0;

void Rotary_Processar_1ms(void) {
    // Lemos o estado atual dos pinos físicos
    uint32_t estado_A = DIGITAL_IO_GetInput(&PIN_ENCODER_A);
    uint32_t estado_B = DIGITAL_IO_GetInput(&PIN_ENCODER_B);

    // Detetar quando o pino A passa de 1 para 0)
    if (estado_A == 0 && ultimo_estado_A == 1) {

        // Se o B ainda for 1, estamos a rodar numa direção. Se for 0, é a outra
        if (estado_B == 1) {
            passos_acumulados++; // Rotação Direita
        } else {
            passos_acumulados--; // Rotação Esquerda
        }
    }
    // Guarda o estado atual para comparar no próximo milissegundo
    ultimo_estado_A = estado_A;

    // Lógica de Multiplicação de Passos e Disparo dos LEDs
    if (passos_acumulados >= (int32_t)rotary_passos_por_acao) {
        rotary_contador++;
        passos_acumulados = 0; // Reinicia o acumulador local

        // Dispara o LED Verde (Incremento) por 50ms
        DIGITAL_IO_SetOutputHigh(&PIN_LED_INC);
        timer_led_inc = 50;
    }
    else if (passos_acumulados <= -(int32_t)rotary_passos_por_acao) {
        rotary_contador--;
        passos_acumulados = 0;

        // Dispara o LED Vermelho (Decremento) por 50ms
        DIGITAL_IO_SetOutputHigh(&PIN_LED_DEC);
        timer_led_dec = 50;
    }


    // A cada milissegundo, subtrai 1. Quando chegar a 0, apaga a luz.
    if (timer_led_inc > 0) {
        timer_led_inc--;
        if (timer_led_inc == 0) {
            DIGITAL_IO_SetOutputLow(&PIN_LED_INC);
        }
    }

    if (timer_led_dec > 0) {
        timer_led_dec--;
        if (timer_led_dec == 0) {
            DIGITAL_IO_SetOutputLow(&PIN_LED_DEC);
        }
    }
}
