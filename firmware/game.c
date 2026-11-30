/*
 * game.c  -  Jogo "Flappy ToF" com niveis de dificuldade.
 */

#include "game.h"
#include "ssd1306.h"
#include "buzzer.h"
#include "lcd_i2c.h"
#include "vl53l0x.h"
#include <stdio.h>
#include <string.h>

// Contadores globais do sistema (definidos em main.c)
extern volatile uint32_t system_ms;
extern volatile uint16_t valor_adc;

// ---- Janela de controlo (mm) -> mapeada para a altura do passaro ----
#define DIST_MIN   50
#define DIST_MAX   300

// ---- Geometria do ecra / passaro ----
#define SCR_W        128
#define SCR_H        64
#define BIRD_X       24
#define BIRD_SZ      6
#define BIRD_TOP_MIN 2
#define BIRD_TOP_MAX (SCR_H - BIRD_SZ - 2)   // = 56

#define NUM_PIPES    3
#define PIPE_W       10

// ---- Dificuldades: nome, velocidade, altura do gap, espacamento ----
typedef struct {
    const char *nome;
    uint8_t speed;
    uint8_t gap;
    uint8_t spacing;
} diff_t;

static const diff_t DIFFS[3] = {
    { "EASY",   1, 30, 64 },   // 0 - facil
    { "NORMAL", 2, 26, 56 },   // 1 - normal
    { "HARD",   3, 20, 48 },   // 2 - dificil
};
static uint8_t cur_diff = 1;    // NORMAL por defeito

typedef struct {
    int16_t x;
    uint8_t gap_y;     // centro do gap
    bool    scored;
} pipe_t;

typedef enum { ST_READY, ST_COUNTDOWN, ST_RUNNING, ST_OVER } game_state_t;

static game_state_t st = ST_READY;
static float    bird_y = 30.0f;
static pipe_t   pipes[NUM_PIPES];
static int32_t  score = 0;
static int32_t  pb[3] = { 0, 0, 0 };    // Personal Best por dificuldade (RAM)
static uint16_t last_valid = 150;
static uint32_t rng = 1;
static uint16_t timer_frames = 0;
static uint8_t  countdown_n = 3;

// Cache do LCD (escrever so quando muda)
static int32_t lcd_last_score = -1;
static int32_t lcd_last_pb = -1;

// ---------------------------------------------------------------------------
//  PRNG (LCG simples) e helpers
// ---------------------------------------------------------------------------
static uint16_t rand16(void) {
    rng = rng * 1103515245u + 12345u;
    return (uint16_t)((rng >> 16) & 0x7FFF);
}

static uint8_t random_gap_y(void) {
    uint8_t gap = DIFFS[cur_diff].gap;
    uint8_t lo = gap / 2 + 4;
    uint8_t hi = SCR_H - gap / 2 - 4;
    return lo + (rand16() % (hi - lo + 1));
}

static void pipes_reset(void) {
    uint8_t sp = DIFFS[cur_diff].spacing;
    for (int i = 0; i < NUM_PIPES; i++) {
        pipes[i].x = SCR_W + i * sp;
        pipes[i].gap_y = random_gap_y();
        pipes[i].scored = false;
    }
}

static int bird_top_from_dist(uint16_t dist) {
    if (dist < DIST_MIN) dist = DIST_MIN;
    if (dist > DIST_MAX) dist = DIST_MAX;
    // dist minima -> fundo (TOP_MAX); dist maxima -> topo (TOP_MIN)
    int span = BIRD_TOP_MAX - BIRD_TOP_MIN;
    return BIRD_TOP_MAX - ((int)(dist - DIST_MIN) * span) / (DIST_MAX - DIST_MIN);
}

static void lcd_update(void) {
    char l[20];
    if (score != lcd_last_score) {
        sprintf(l, "SCORE: %-9ld", score);
        LCD_PrintAt(0, 0, l);
        lcd_last_score = score;
    }
    if (pb[cur_diff] != lcd_last_pb) {
        sprintf(l, "PB(%s):%4ld", DIFFS[cur_diff].nome, pb[cur_diff]);
        // garante 16 col (pad)
        int n = strlen(l);
        while (n < 16) l[n++] = ' ';
        l[16] = 0;
        LCD_PrintAt(0, 1, l);
        lcd_last_pb = pb[cur_diff];
    }
}

static void render_play(void) {
    char buf[12];
    uint8_t gap = DIFFS[cur_diff].gap;
    SSD1306_Clear();
    for (int i = 0; i < NUM_PIPES; i++) {
        int gap_top = pipes[i].gap_y - gap / 2;
        int gap_bot = pipes[i].gap_y + gap / 2;
        SSD1306_FillRect(pipes[i].x, 0, PIPE_W, gap_top, 1);
        SSD1306_FillRect(pipes[i].x, gap_bot, PIPE_W, SCR_H - gap_bot, 1);
    }
    int by = (int)bird_y;
    SSD1306_FillRect(BIRD_X, by, BIRD_SZ, BIRD_SZ, 1);
    SSD1306_DrawPixel(BIRD_X + 4, by + 1, 0);   // olho
    sprintf(buf, "%ld", score);
    SSD1306_DrawString(2, 0, buf);
    SSD1306_Display();
}

// ---------------------------------------------------------------------------
//  API
// ---------------------------------------------------------------------------
void Game_Enter(void) {
    st = ST_READY;
    score = 0;
    bird_y = 30.0f;
    rng = system_ms ^ ((uint32_t)valor_adc << 3) ^ 0xA5A5u;
    if (rng == 0) rng = 1;
    lcd_last_score = -1;   // forca refresh do LCD
    lcd_last_pb = -1;
    timer_frames = 0;
}

void Game_SetDifficulty(uint8_t level) {
    if (level > 2) level = 2;
    cur_diff = level;
    Game_Enter();          // recomeca a ronda no novo nivel
}

uint8_t     Game_GetDifficulty(void)     { return cur_diff; }
const char *Game_GetDifficultyName(void) { return DIFFS[cur_diff].nome; }

game_event_t Game_Frame(uint16_t dist_mm) {
    game_event_t ev = GAME_EVT_NONE;
    uint8_t gap = DIFFS[cur_diff].gap;
    bool hand_in_window = (dist_mm != VL53L0X_INVALID) &&
                          (dist_mm >= DIST_MIN) && (dist_mm <= DIST_MAX);

    // Atualiza o alvo do passaro (filtro passa-baixo)
    if (dist_mm != VL53L0X_INVALID) last_valid = dist_mm;
    int target = bird_top_from_dist(last_valid);
    bird_y = bird_y * 0.6f + (float)target * 0.4f;

    switch (st) {
    case ST_READY: {
        char buf[20];
        SSD1306_Clear();
        SSD1306_DrawString(28, 6, "FLAPPY TOF");
        sprintf(buf, "NIVEL: %s", DIFFS[cur_diff].nome);
        SSD1306_DrawString(18, 24, buf);
        SSD1306_DrawString(8, 44, "MOVE HAND TO");
        SSD1306_DrawString(44, 54, "START");
        SSD1306_Display();
        lcd_update();
        if (hand_in_window) {
            st = ST_COUNTDOWN;
            countdown_n = 3;
            timer_frames = 0;
        }
        break;
    }

    case ST_COUNTDOWN: {
        char n[2] = { (char)('0' + countdown_n), 0 };
        SSD1306_Clear();
        SSD1306_DrawString(61, 28, n);
        SSD1306_Display();
        if (timer_frames == 0) Buzzer_Beep();
        timer_frames++;
        if (timer_frames >= 12) {       // ~0.6s por numero
            timer_frames = 0;
            if (countdown_n > 1) {
                countdown_n--;
            } else {
                pipes_reset();
                score = 0;
                Buzzer_PlayStart();
                st = ST_RUNNING;
            }
        }
        break;
    }

    case ST_RUNNING: {
        uint8_t speed = DIFFS[cur_diff].speed;
        uint8_t sp = DIFFS[cur_diff].spacing;
        // Move tubos + score + reciclagem
        for (int i = 0; i < NUM_PIPES; i++) {
            pipes[i].x -= speed;
            if (!pipes[i].scored && (pipes[i].x + PIPE_W) < BIRD_X) {
                pipes[i].scored = true;
                score++;
            }
            if (pipes[i].x + PIPE_W < 0) {
                int16_t maxx = 0;
                for (int j = 0; j < NUM_PIPES; j++)
                    if (pipes[j].x > maxx) maxx = pipes[j].x;
                pipes[i].x = maxx + sp;
                pipes[i].gap_y = random_gap_y();
                pipes[i].scored = false;
            }
        }
        // Colisao
        int by = (int)bird_y;
        bool hit = false;
        for (int i = 0; i < NUM_PIPES; i++) {
            if (BIRD_X + BIRD_SZ > pipes[i].x && BIRD_X < pipes[i].x + PIPE_W) {
                int gap_top = pipes[i].gap_y - gap / 2;
                int gap_bot = pipes[i].gap_y + gap / 2;
                if (by < gap_top || by + BIRD_SZ > gap_bot) { hit = true; break; }
            }
        }
        if (by < 0 || by + BIRD_SZ > SCR_H) hit = true;

        render_play();
        lcd_update();

        if (hit) {
            st = ST_OVER;
            timer_frames = 0;
            if (score > pb[cur_diff]) {
                pb[cur_diff] = score;
                Buzzer_PlayNewPB();
                ev = GAME_EVT_NEW_PB;
            } else {
                Buzzer_PlayGameOver();
                ev = GAME_EVT_OVER;
            }
        }
        break;
    }

    case ST_OVER: {
        char buf[16];
        SSD1306_Clear();
        SSD1306_DrawString(28, 6, "GAME OVER");
        sprintf(buf, "SCORE %ld", score);
        SSD1306_DrawString(28, 26, buf);
        sprintf(buf, "PB %ld (%s)", pb[cur_diff], DIFFS[cur_diff].nome);
        SSD1306_DrawString(6, 44, buf);
        SSD1306_Display();
        lcd_update();
        timer_frames++;
        if (timer_frames >= 50) {       // ~2.5s -> volta a READY (mantem PB)
            Game_Enter();
        }
        break;
    }
    }

    return ev;
}

int32_t Game_GetScore(void) { return score; }
int32_t Game_GetPB(void)    { return pb[cur_diff]; }
