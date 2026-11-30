/*
 * medicao.c  -  Modo Medicao.
 *   OLED: visual/dinamico  -> grafico de distancia ao vivo (osciloscopio) +
 *         linha do limiar + moldura de "alarme" quando ha presenca.
 *   LCD : dashboard de valores fixos -> temp/hum + limiar + estado.
 */

#include "medicao.h"
#include "ssd1306.h"
#include "lcd_i2c.h"
#include "vl53l0x.h"
#include "ldr.h"
#include <stdio.h>
#include <string.h>

// Grandezas do AHT10 (definidas em aht10_sensor.c)
extern volatile float temperatura_c;
extern volatile float humidade_rh;
extern volatile uint16_t valor_ldr;   // valor ADC do LDR (lido no main)

volatile uint16_t threshold_mm = 200;   // default
volatile bool     presenca = false;

// ---- Grafico (osciloscopio) ----
#define GRAPH_TOP   14
#define GRAPH_BOT   62
#define GRAPH_H     (GRAPH_BOT - GRAPH_TOP)   // 48 px
#define GRAPH_MAX   600                        // mm correspondentes a barra cheia (resolucao na zona util)

static uint8_t hist[SSD1306_W];   // altura (px) por coluna
static uint8_t throttle = 0;

// converte distancia (mm) em altura de barra (0..GRAPH_H)
static uint8_t dist_to_h(uint16_t dist, bool valido) {
    if (!valido) return 0;
    uint32_t h = (uint32_t)dist * GRAPH_H / GRAPH_MAX;
    if (h > GRAPH_H) h = GRAPH_H;
    return (uint8_t)h;
}

void Medicao_Frame(uint16_t dist_mm) {
    // Chamado a 20 FPS -> agir a cada 2 (~10 FPS): grafico fluido sem saturar o I2C
    if (++throttle < 2) return;
    throttle = 0;

    bool valido = (dist_mm != VL53L0X_INVALID);
    presenca = valido && (dist_mm < threshold_mm);

    // Faz scroll do historico e insere a nova amostra a direita
    for (int i = 0; i < SSD1306_W - 1; i++) hist[i] = hist[i + 1];
    hist[SSD1306_W - 1] = dist_to_h(dist_mm, valido);

    char buf[20];

    // ---------------- OLED (dinamico) ----------------
    SSD1306_Clear();

    // Cabecalho: distancia + limiar (valores numericos)
    if (valido) sprintf(buf, "D:%4umm TH:%3u", dist_mm, threshold_mm);
    else        sprintf(buf, "D:----mm TH:%3u", threshold_mm);
    SSD1306_DrawString(2, 2, buf);

    // Grafico de barras (silhueta da distancia ao longo do tempo)
    for (int x = 0; x < SSD1306_W; x++) {
        uint8_t h = hist[x];
        if (h > 0) SSD1306_FillRect(x, GRAPH_BOT - h, 1, h, 1);
    }

    // Linha do limiar (tracejada)
    uint8_t h_th = dist_to_h(threshold_mm, true);
    int y_th = GRAPH_BOT - h_th;
    for (int x = 0; x < SSD1306_W; x += 4) SSD1306_DrawPixel(x, y_th, 1);

    // Moldura de "alarme" quando ha presenca (obstaculo dentro do limiar)
    if (presenca) {
        SSD1306_FillRect(0, 0, SSD1306_W, 1, 1);
        SSD1306_FillRect(0, SSD1306_H - 1, SSD1306_W, 1, 1);
        SSD1306_FillRect(0, 0, 1, SSD1306_H, 1);
        SSD1306_FillRect(SSD1306_W - 1, 0, 1, SSD1306_H, 1);
    }

    SSD1306_Display();

    // ---------------- LCD (dashboard fixo) ----------------
    int t_int = (int)temperatura_c;
    int t_dec = (int)((temperatura_c - t_int) * 10);
    int h_int = (int)humidade_rh;
    int h_dec = (int)((humidade_rh - h_int) * 10);

    sprintf(buf, "T:%2d.%dC H:%2d.%d%%", t_int, t_dec, h_int, h_dec);
    LCD_PrintAt(0, 0, buf);

    // O limiar (TH) fica no OLED; aqui mostramos o indice de luz do LDR (0..9) + presenca.
    sprintf(buf, "LUZ:%u/9 %-6s", LDR_IndexFromRaw(valor_ldr), presenca ? "ALVO!" : "LIVRE");
    LCD_PrintAt(0, 1, buf);
}
