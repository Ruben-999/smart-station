/*
 * system_mode.c  -  Maquina de estados dos modos principais (Medicao / Jogo).
 */

#include "system_mode.h"
#include "game.h"
#include "medicao.h"
#include "ssd1306.h"
#include "buzzer.h"
#include "vl53l0x.h"
#include "can_handler.h"
#include "radar.h"
#include "rotary_handler.h"

// Globais do main / outros modulos
extern volatile uint16_t distancia_mm;   // ultima distancia valida (partilhada com CAN/medicao)
extern volatile bool     dist_stream;     // streaming de texto (so faz sentido em Medicao)

volatile modo_sistema_t modo_sistema = MODO_MEDICAO;

static void splash(const char *l1, const char *l2) {
    SSD1306_Clear();
    SSD1306_DrawString(20, 20, l1);
    if (l2) SSD1306_DrawString(20, 36, l2);
    SSD1306_Display();
}

void SystemMode_Set(modo_sistema_t novo) {
    modo_sistema = novo;

    if (novo == MODO_JOGO) {
        dist_stream = false;          // evita streaming de texto durante o jogo
        Buzzer_Beep();
        splash("MODO JOGO", "FLAPPY TOF");
        Game_Enter();                 // o jingle PlayStart toca no arranque da ronda
    } else {
        Buzzer_Beep();
        splash("MODO MEDICAO", 0);
    }
}

void SystemMode_Frame(void) {
    // Leitura NAO-BLOQUEANTE do sensor (uma amostra ~cada 33ms; frame a cada 50ms)
    uint16_t d = distancia_mm;        // valor por defeito = ultimo valido
    if (VL53L0X_RangeReady()) {
        uint16_t r = VL53L0X_GetRange_mm();
        d = r;                                  // pode ser VL53L0X_INVALID (sem alvo)
        if (r != VL53L0X_INVALID) distancia_mm = r;
    }

    if (modo_sistema == MODO_JOGO) {
        game_event_t ev = Game_Frame(d);
        if (ev == GAME_EVT_OVER || ev == GAME_EVT_NEW_PB) {
            CAN_Send_Game(Game_GetScore(), Game_GetPB(), Game_GetDifficulty());
        }
    } else {
        Medicao_Frame(d);
    }

    // Saidas fisicas (shift registers): barra LED + 7-seg duplo (rotary) + buzzer ativo.
    // A barra LED e o alarme so atuam em Modo Medicao; o 7-seg (rotary) em ambos.
    Radar_Update(d, threshold_mm, rotary_contador,
                 modo_sistema == MODO_MEDICAO);
}
