/*
 * radar.c  -  Barra radar (10 LEDs) + 7-seg duplo (rotary) + buzzer ativo (alarme),
 *             tudo via shift registers. (O LDR passou a ser mostrado no LCD.)
 */

#include "radar.h"
#include "shift_register.h"
#include "buzzer_ativo.h"
#include "vl53l0x.h"

// Fonte 7-seg (catodo comum, sem DP): bit0=A, bit1=B, ... bit6=G
static const uint8_t SEG_FONT[10] = {
    0x3F, // 0
    0x06, // 1
    0x5B, // 2
    0x4F, // 3
    0x66, // 4
    0x6D, // 5
    0x7D, // 6
    0x07, // 7
    0x7F, // 8
    0x6F  // 9
};

#define LED_STEP_MM   20
#define LED_COUNT     10
#define BAND_MM       (LED_STEP_MM * LED_COUNT)   // 200 mm de "alcance" da barra

static uint8_t last_leds   = 0;
static bool    last_danger = false;

// Nº de LEDs (0..10) em funcao da distancia ao limiar (degrau fixo 20 mm/LED).
//  dist >= threshold+200  -> 0  (longe)
//  dist == threshold      -> 10 (no limiar)
static uint8_t leds_from_dist(uint16_t dist, uint16_t threshold, bool valido) {
    if (!valido) return 0;
    int32_t top = (int32_t)threshold + BAND_MM;
    if ((int32_t)dist >= top) return 0;
    int32_t n = (top - (int32_t)dist) / LED_STEP_MM;
    if (n < 0)         n = 0;
    if (n > LED_COUNT) n = LED_COUNT;
    return (uint8_t)n;
}

// Mapeia a profundidade dentro do limiar -> cadencia do buzzer ativo (5 niveis discretos,
// para o padrao nao reiniciar a cada frame). Mais perto = mais rapido; contacto = continuo.
static void update_alarme(bool danger, uint16_t dist, uint16_t threshold) {
    if (!danger) { BuzzerAtivo_SetAlarm(0, 0); return; }

    uint16_t prof = (dist < threshold) ? (uint16_t)(threshold - dist) : 0;
    uint16_t frac = threshold ? (uint16_t)((uint32_t)prof * 4u / threshold) : 4;  // 0..4

    switch (frac) {
        case 0:  BuzzerAtivo_SetAlarm(150, 350); break;  // acabou de entrar -> beep lento
        case 1:  BuzzerAtivo_SetAlarm(120, 240); break;
        case 2:  BuzzerAtivo_SetAlarm(100, 150); break;
        case 3:  BuzzerAtivo_SetAlarm( 80,  80); break;  // muito perto -> beep rapido
        default: BuzzerAtivo_SetAlarm(200,   0); break;  // contacto -> som continuo
    }
}

void Radar_Update(uint16_t dist, uint16_t threshold, int32_t rotary,
                  bool radar_active) {
    bool valido = (dist != VL53L0X_INVALID);

    // --- Barra LED + perigo (apenas em Modo Medicao) ---
    uint8_t nleds  = 0;
    bool    danger = false;
    if (radar_active) {
        nleds  = leds_from_dist(dist, threshold, valido);
        danger = valido && (dist < threshold);
    }
    last_leds   = nleds;
    last_danger = danger;

    uint16_t leds_mask = (nleds >= LED_COUNT) ? 0x3FFu
                                              : (uint16_t)((1u << nleds) - 1u);

    // --- 7-seg duplo: contador do rotary (|x| % 100) ---
    uint32_t v  = (uint32_t)((rotary < 0) ? -rotary : rotary) % 100u;
    uint8_t  d1 = SEG_FONT[v / 10u];
    uint8_t  d2 = SEG_FONT[v % 10u];

    // --- Compor os 4 bytes (ver mapa de bits em shift_register.h) ---
    // SR1: barra radar LED1-8 | SR2: LED9(Q0)+LED10(Q1) | SR3/SR4: 7-seg duplo DIG1/DIG2
    uint8_t c1 = (uint8_t)(leds_mask & 0xFFu);                          // SR1: LED1..LED8
    uint8_t c2 = (uint8_t)( ((leds_mask >> 8) & 1u)                     // SR2 Q0: LED9
                          | (((leds_mask >> 9) & 1u) << 1) );           // SR2 Q1: LED10
    uint8_t c3 = d1;                                                    // SR3: DIG1 (A-G)
    uint8_t c4 = d2;                                                    // SR4: DIG2 (A-G)

    ShiftReg_Write(c1, c2, c3, c4);

    // --- Buzzer ativo (alarme de proximidade) ---
    update_alarme(danger, dist, threshold);
}

uint8_t Radar_GetLeds(void)   { return last_leds; }
bool    Radar_GetDanger(void) { return last_danger; }
