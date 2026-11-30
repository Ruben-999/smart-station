/*
 * lcd_i2c.h
 *
 *  Driver para LCD HD44780 16x2 via expansor I2C PCF8574 (modo 4 bits).
 *  Mesmo barramento I2C do AHT10/VL53L0X/OLED.
 *
 *  Mapeamento tipico do backpack PCF8574:
 *    P0=RS  P1=RW  P2=EN  P3=Backlight  P4..P7=D4..D7
 *
 *  Created on: 2026
 *      Author: Ruben
 */

#ifndef LCD_I2C_H_
#define LCD_I2C_H_

#include "DAVE.h"

// Endereco I2C (convencao do projeto: 7-bit deslocado <<1). Confirmado 0x27.
#define LCD_ADDR    (0x27 << 1)

void LCD_Init(void);
void LCD_Clear(void);
void LCD_SetCursor(uint8_t col, uint8_t row);          // col 0..15, row 0..1
void LCD_Print(const char *s);
void LCD_PrintAt(uint8_t col, uint8_t row, const char *s);
void LCD_Backlight(uint8_t on);

#endif /* LCD_I2C_H_ */
