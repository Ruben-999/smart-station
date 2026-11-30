/*
 * ssd1306.h
 *
 *  Driver para o display OLED SSD1306 128x64 (I2C, mesmo barramento do AHT10/VL53L0X).
 *  Usa um framebuffer em RAM (1024 bytes) e envia tudo de uma vez no Display().
 *
 *  Created on: 2026
 *      Author: Ruben
 */

#ifndef SSD1306_H_
#define SSD1306_H_

#include "DAVE.h"

// Endereco I2C (convencao do projeto: 7-bit deslocado <<1). 0x3C tipico; 0x3D alternativo.
#define SSD1306_ADDR    (0x3C << 1)

#define SSD1306_W   128
#define SSD1306_H   64

void SSD1306_Init(void);
void SSD1306_Clear(void);                 // limpa o framebuffer (nao envia)
void SSD1306_Display(void);               // envia o framebuffer para o ecra
void SSD1306_DrawPixel(int x, int y, uint8_t on);
void SSD1306_FillRect(int x, int y, int w, int h, uint8_t on);
void SSD1306_DrawChar(int x, int y, char c);     // fonte 5x7
void SSD1306_DrawString(int x, int y, const char *s);

#endif /* SSD1306_H_ */
