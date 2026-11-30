/*
 * buzzer.c  -  Buzzer passivo via PWM (CCU4) com sequenciador de notas.
 *
 *  Requer a App DAVE "PWM" (instancia PWM_0) ligada a um pino CCU4.
 *  Se a tua versao do DAVE usar nomes de API diferentes, ajustar buzzer_set_freq().
 */

#include "buzzer.h"

// Nota: frequencia (Hz) + duracao (ms). freq = 0 -> pausa (silencio).
typedef struct {
    uint16_t freq;
    uint16_t dur;
} note_t;

// Estado do sequenciador
static const note_t *cur_seq = 0;
static uint8_t  cur_len = 0;
static uint8_t  cur_idx = 0;
static uint16_t cur_timer = 0;

// Melodias
static const note_t seq_beep[]   = { {1200, 60} };
static const note_t seq_start[]  = { {660, 90}, {0, 40}, {880, 140} };
static const note_t seq_over[]   = { {400, 160}, {300, 160}, {200, 280} };
static const note_t seq_pb[]     = { {784, 100}, {988, 100}, {1318, 220} };

// ---------------------------------------------------------------------------
//  Acesso ao PWM (DAVE PWM App). duty 50% = som; 0 = silencio.
//  PWM_SetDutyCycle usa unidades de 0.01% -> 5000 = 50%.
// ---------------------------------------------------------------------------
static void buzzer_set_freq(uint16_t freq) {
    if (freq == 0) {
        PWM_Stop(&PWM_0);
    } else {
        // duty cycle em unidades de 0.01% -> 5000 = 50%
        PWM_SetFreqAndDutyCycle(&PWM_0, (uint32_t)freq, 5000);
        PWM_Start(&PWM_0);
    }
}

static void buzzer_play(const note_t *seq, uint8_t len) {
    cur_seq = seq;
    cur_len = len;
    cur_idx = 0;
    cur_timer = 0;   // forca o carregamento da 1a nota no proximo tick
}

// ---------------------------------------------------------------------------
//  API
// ---------------------------------------------------------------------------
void Buzzer_Init(void) {
    cur_seq = 0;
    buzzer_set_freq(0);   // silencio
}

void Buzzer_Tick_1ms(void) {
    if (cur_seq == 0) return;

    if (cur_timer > 0) {
        cur_timer--;
        return;
    }

    // Tempo da nota anterior esgotado -> avanca
    if (cur_idx >= cur_len) {
        buzzer_set_freq(0);   // fim da melodia
        cur_seq = 0;
        return;
    }

    buzzer_set_freq(cur_seq[cur_idx].freq);
    cur_timer = cur_seq[cur_idx].dur;
    cur_idx++;
}

void Buzzer_Note(uint16_t freq_hz) {
    cur_seq = 0;            // cancela qualquer melodia
    buzzer_set_freq(freq_hz);
}

void Buzzer_Beep(void)       { buzzer_play(seq_beep,  1); }
void Buzzer_PlayStart(void)  { buzzer_play(seq_start, sizeof(seq_start)/sizeof(note_t)); }
void Buzzer_PlayGameOver(void){buzzer_play(seq_over,  sizeof(seq_over)/sizeof(note_t)); }
void Buzzer_PlayNewPB(void)  { buzzer_play(seq_pb,    sizeof(seq_pb)/sizeof(note_t)); }
