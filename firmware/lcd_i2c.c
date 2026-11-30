/*
 * lcd_i2c.c  -  LCD HD44780 16x2 via PCF8574 (I2C, modo 4 bits).
 */

#include "lcd_i2c.h"
#include <string.h>

// Bits de controlo no PCF8574
#define LCD_RS  0x01
#define LCD_RW  0x02
#define LCD_EN  0x04
#define LCD_BL  0x08   // backlight

// Contador de milissegundos do sistema (incrementado no tick de 1ms em main.c)
extern volatile uint32_t system_ms;

static uint8_t s_backlight = LCD_BL;   // backlight ligado por defeito

static void lcd_delay_ms(uint32_t ms) {
    uint32_t t0 = system_ms;
    while ((system_ms - t0) < ms) { /* espera o tick de 1ms */ }
}

// Delay aproximado em microsegundos (busy-wait calibrado pela frequencia do core).
// Necessario porque o HD44780 precisa de ~37-50us entre operacoes, mais lento
// do que uma transacao I2C a 400kHz.
static void lcd_delay_us(uint32_t us) {
    volatile uint32_t n = (SystemCoreClock / 1000000U) * us / 3U;
    while (n--) { __NOP(); }
}

// Escreve um byte nas saidas do PCF8574
static void pcf_write(uint8_t data) {
    I2C_MASTER_Transmit(&I2C_MASTER_0, true, LCD_ADDR, &data, 1, true);
}

// Pulso de enable robusto: data estavel -> EN alto -> EN baixo (latch) -> espera execucao
static void lcd_pulse(uint8_t data) {
    pcf_write(data);            // setup dos dados com EN baixo
    lcd_delay_us(1);
    pcf_write(data | LCD_EN);   // EN alto
    lcd_delay_us(1);
    pcf_write(data & ~LCD_EN);  // EN baixo -> o LCD le os dados
    lcd_delay_us(50);           // tempo de execucao do comando
}

// Envia um nibble (os 4 bits altos de 'nibble') com RS=comando(0)/dados(1)
static void lcd_write4(uint8_t nibble, uint8_t rs) {
    uint8_t data = (nibble & 0xF0) | s_backlight | (rs ? LCD_RS : 0);
    lcd_pulse(data);
}

// Envia um byte completo (dois nibbles)
static void lcd_send(uint8_t value, uint8_t rs) {
    lcd_write4(value & 0xF0, rs);          // nibble alto
    lcd_write4((value << 4) & 0xF0, rs);   // nibble baixo
}

static void lcd_cmd(uint8_t c)  { lcd_send(c, 0); }
static void lcd_data(uint8_t d) { lcd_send(d, 1); }

// ---------------------------------------------------------------------------
//  API
// ---------------------------------------------------------------------------
void LCD_Init(void) {
    lcd_delay_ms(50);                        // espera pos power-on

    // Sequencia de arranque para forcar modo 8-bit, depois mudar para 4-bit
    lcd_write4(0x30, 0); lcd_delay_us(4500);
    lcd_write4(0x30, 0); lcd_delay_us(200);
    lcd_write4(0x30, 0); lcd_delay_us(200);
    lcd_write4(0x20, 0); lcd_delay_us(200);  // muda para 4 bits

    lcd_cmd(0x28);   // function set: 4-bit, 2 linhas, 5x8
    lcd_cmd(0x08);   // display off
    lcd_cmd(0x01);   // clear
    lcd_delay_us(2000);   // clear demora 1.52ms -> delay PRECISO em us
    lcd_cmd(0x06);   // entry mode: incrementa, sem shift
    lcd_cmd(0x0C);   // display on, cursor off, blink off
}

void LCD_Clear(void) {
    lcd_cmd(0x01);
    lcd_delay_us(2000);   // 1.52ms reais -> delay preciso (nao depender do tick de 1ms)
}

void LCD_SetCursor(uint8_t col, uint8_t row) {
    static const uint8_t row_off[2] = { 0x00, 0x40 };
    if (row > 1) row = 1;
    lcd_cmd(0x80 | (col + row_off[row]));
}

void LCD_Print(const char *s) {
    while (*s) lcd_data((uint8_t)*s++);
}

void LCD_PrintAt(uint8_t col, uint8_t row, const char *s) {
    LCD_SetCursor(col, row);
    LCD_Print(s);
}

void LCD_Backlight(uint8_t on) {
    s_backlight = on ? LCD_BL : 0x00;
    pcf_write(s_backlight);   // aplica imediatamente
}
