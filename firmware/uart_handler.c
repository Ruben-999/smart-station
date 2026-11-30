/*
 * uart_handler.c
 *
 *  Created on: Mar 18, 2026
 *      Author: Ruben
 */

#include "uart_handler.h"
#include "rtc_timer.h"
#include "rotary_handler.h"
#include "vl53l0x.h"
#include "ssd1306.h"
#include "buzzer.h"
#include "lcd_i2c.h"
#include "system_mode.h"
#include "game.h"
#include "medicao.h"
#include "shift_register.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// Variáveis partilhadas com o main (extern)
extern volatile uint16_t valor_adc;
extern volatile uint32_t cadencia_ms;
extern volatile float temperatura_c;
extern volatile float humidade_rh;
extern volatile uint32_t can_id_filtro;
extern volatile bool dist_stream;        // streaming de distancia (VL53L0X)

extern volatile struct {
    int seconds;
    int minutes;
    int hours;
    int days;
} timer;

// ====================================================================
//  Abstração de interface dupla (USB/Docklight  <->  HC-05/Bluetooth)
// ====================================================================

// Interface ativa. Alternada pelo 2o botao fisico (Button_Comm_ISRHandler no main).
volatile comm_mode_t modo_comunicacao = COMM_USB;

#define RX_BUFFER_SIZE 50

// Estado de rececao independente para cada UART
typedef struct {
    uint8_t buffer[RX_BUFFER_SIZE];
    uint8_t index;
    uint8_t byte;       // byte temporario alimentado por UART_Receive
    bool    ready;      // linha completa pronta a processar
} uart_rx_state_t;

static uart_rx_state_t rx_usb;   // UART_0
static uart_rx_state_t rx_bt;    // UART_1

// Devolve o handle da UART correspondente a uma interface
static const UART_t *uart_handle(comm_mode_t modo) {
    return (modo == COMM_USB) ? &UART_0 : &UART_1;
}

// Envia texto para a interface ATIVA
void UART_Responder(const char *msg) {
    UART_Transmit((UART_t *)uart_handle(modo_comunicacao), (uint8_t *)msg, strlen(msg));
}

// Envia texto para uma interface ESPECIFICA (independentemente da que esta ativa)
void UART_EnviarPara(comm_mode_t alvo, const char *msg) {
    UART_Transmit((UART_t *)uart_handle(alvo), (uint8_t *)msg, strlen(msg));
}

// Notifica AMBAS as interfaces do estado atual (chamar a seguir a uma troca de modo).
// Assim cada lado sabe sempre se esta "ATIVO" (a receber) ou "em PAUSA".
void UART_NotificarModo(void) {
    if (modo_comunicacao == COMM_USB) {
        UART_EnviarPara(COMM_USB, "\r\n[MODO] Docklight ATIVO (a receber comandos)\r\n");
        UART_EnviarPara(COMM_BT,  "\r\n[MODO] Docklight ativo - Bluetooth em PAUSA\r\n");
    } else {
        UART_EnviarPara(COMM_USB, "\r\n[MODO] Bluetooth ativo - Docklight em PAUSA\r\n");
        UART_EnviarPara(COMM_BT,  "\r\n[MODO] Bluetooth ATIVO (a receber comandos)\r\n");
    }
}

// Arranca a rececao do primeiro caracter nas DUAS UARTs
void Iniciar_Rececao_UART(void) {
    UART_Receive(&UART_0, &rx_usb.byte, 1);
    UART_Receive(&UART_1, &rx_bt.byte, 1);
}

// Lógica comum de montagem de linha (partilhada pelas duas ISRs)
static void uart_rx_byte(uart_rx_state_t *st) {
    uint8_t b = st->byte;

    if (b == '\r' || b == '\n') {
        if (st->index > 0) {            // ignora "Enter" vazio
            st->buffer[st->index] = '\0';
            st->ready = true;
        }
    } else {
        if (st->index < (RX_BUFFER_SIZE - 1)) {
            st->buffer[st->index++] = b;
        }
    }
}

// Callback de rececao da UART_0 (USB / Docklight)
void uart_rx_isr(void) {
    uart_rx_byte(&rx_usb);
    UART_Receive(&UART_0, &rx_usb.byte, 1);   // re-arma para o proximo byte
}

// Callback de rececao da UART_1 (HC-05 / Bluetooth)
void uart1_rx_isr(void) {
    uart_rx_byte(&rx_bt);
    UART_Receive(&UART_1, &rx_bt.byte, 1);
}

// Limpa um estado de rececao (depois de processado/descartado)
static void uart_rx_reset(uart_rx_state_t *st) {
    st->index = 0;
    st->ready = false;
    memset(st->buffer, 0, RX_BUFFER_SIZE);
}

// ====================================================================
//  Processamento de comandos (so da interface ATIVA)
// ====================================================================

void Processar_Comando(void) {
    // Estado ativo e estado inativo consoante o modo selecionado
    uart_rx_state_t *ativo    = (modo_comunicacao == COMM_USB) ? &rx_usb : &rx_bt;
    uart_rx_state_t *inativo  = (modo_comunicacao == COMM_USB) ? &rx_bt  : &rx_usb;
    comm_mode_t      m_inativo = (modo_comunicacao == COMM_USB) ? COMM_BT : COMM_USB;

    // Bloqueio: nao executa comandos da interface INATIVA. Avisa nessa interface e descarta.
    if (inativo->ready) {
        UART_EnviarPara(m_inativo,
            (modo_comunicacao == COMM_BT)
              ? "[PAUSA] Modo Bluetooth ativo. Docklight nao processa comandos.\r\n"
              : "[PAUSA] Modo Docklight ativo. Bluetooth nao processa comandos.\r\n");
        uart_rx_reset(inativo);
    }

    // Só processa se a interface ativa tiver um comando completo
    if (!ativo->ready) {
        return;
    }

    uint8_t *rx_buffer = ativo->buffer;
    static char resposta[80]; // Buffer temporário para construir a resposta

    // Comando: Consultar ADC
    if (strcmp((char*)rx_buffer, "ADC") == 0) {
        sprintf(resposta, "Valor atual do ADC: %d\r\n", valor_adc);
        UART_Responder(resposta);
    }
    // Comando: Consultar Cadência
    else if (strcmp((char*)rx_buffer, "GET_CAD") == 0) {
        sprintf(resposta, "Cadencia atual: %lu ms\r\n", cadencia_ms);
        UART_Responder(resposta);
    }
    // Comando: Mudar Cadência
    // Usamos strncmp com 8 para verificar apenas os primeiros 8 caracteres ("SET_CAD ")
    else if (strncmp((char*)rx_buffer, "SET_CAD ", 8) == 0) {
        uint32_t nova_cadencia = 0;

        // sscanf extrai o número que vem a seguir ao texto
        if (sscanf((char*)rx_buffer, "SET_CAD %lu", &nova_cadencia) == 1) {

            if (nova_cadencia > 0) {

            	cadencia_ms = nova_cadencia; // Atualiza a variável
            	sprintf(resposta, "Cadencia alterada com sucesso para: %lu ms\r\n", cadencia_ms);

        } else {
          sprintf(resposta, "Erro: A cadencia tem de ser maior que 0!\r\n");
        }
        UART_Responder(resposta);
    }
    }

    //Comando Get_Time
    else if (strcmp((char*)rx_buffer, "GET_TIME") == 0) {
            // Formatar com %02d para colocar zeros à esquerda (09:05:02 em vez de 9:5:2)
            sprintf(resposta, "Tempo de Execucao: %d dias, %02d:%02d:%02d\r\n", relogio.days, relogio.hours, relogio.minutes, relogio.seconds);
            UART_Responder(resposta);
    }

    //Comando Set_Time
    else if (strncmp((char*)rx_buffer, "SET_TIME ", 9) == 0) {
            int h = 0, m = 0, s = 0;

            // Extrai as horas, minutos e segundos da string
            if (sscanf((char*)rx_buffer, "SET_TIME %d %d %d", &h, &m, &s) == 3) {

                // Validações
                if (h >= 0 && h < 24 && m >= 0 && m < 60 && s >= 0 && s < 60) {
                    relogio.hours = h;
                    relogio.minutes = m;
                    relogio.seconds = s;
                    sprintf(resposta, "Relogio acertado para: %02d:%02d:%02d\r\n", relogio.hours, relogio.minutes, relogio.seconds);
                } else {
                    sprintf(resposta, "Erro: Insira horas (0-23), minutos (0-59) e segundos (0-59) validos!\r\n");
                }
            }
            UART_Responder(resposta);
        }

    	// Comando para dar Reset ao timer (RESET_TIMER)
        else if (strcmp((char*)rx_buffer, "RESET_TIMER") == 0) {
            RTC_Reset();

            sprintf(resposta, "Relogio reiniciado para 0 dias, 00:00:00!\r\n");
            UART_Responder(resposta);
        }
    	// Comando Ler Temperatura
        else if (strcmp((char*)rx_buffer, "GET_TEMP") == 0) {
            int temp_int = (int)temperatura_c;
            int temp_dec = (int)((temperatura_c - temp_int) * 100); // 2 casas decimais

            sprintf(resposta, "Temperatura: %d.%02d C\r\n", temp_int, temp_dec);
            UART_Responder(resposta);
        }
        // Comando Ler Humidade
        else if (strcmp((char*)rx_buffer, "GET_HUM") == 0) {
            int hum_int = (int)humidade_rh;
            int hum_dec = (int)((humidade_rh - hum_int) * 100);

            // Usamos %% para escrever o símbolo %
            sprintf(resposta, "Humidade: %d.%02d %%\r\n", hum_int, hum_dec);
            UART_Responder(resposta);
        }
    	// Comando Selecionar o CAN ID
        else if (strncmp((char*)rx_buffer, "SET_CAN_ID ", 11) == 0) {
            uint32_t novo_id = 0;

            // Usamos %lx para ler letras em Hexadecimal (ex: 4C4)
            if (sscanf((char*)rx_buffer, "SET_CAN_ID %lx", &novo_id) == 1) {
                can_id_filtro = novo_id;
                sprintf(resposta, "A escutar rede CAN pelo ID: 0x%lX\r\n", can_id_filtro);
            } else {
                sprintf(resposta, "Erro: Use formato HEX. Ex: SET_CAN_ID 4C4\r\n");
            }
            UART_Responder(resposta);
        }
        // Consultar o Contador Rotary Encoder
        else if (strcmp((char*)rx_buffer, "GET_ROTARY_CONT") == 0) {
            sprintf(resposta, "Contador Rotary: %ld\r\n", rotary_contador);
            UART_Responder(resposta);
        }
       // Definir um valor manual para o Contador
        else if (strncmp((char*)rx_buffer, "SET_ROTARY_CONT ", 16) == 0) {
            int32_t novo_val = 0;
            if (sscanf((char*)rx_buffer, "SET_ROTARY_CONT %ld", &novo_val) == 1) {
               rotary_contador = novo_val;
               sprintf(resposta, "Contador redefinido para: %ld\r\n", rotary_contador);
            } else {
               sprintf(resposta, "Erro: Insira um numero valido.\r\n");
            }
            UART_Responder(resposta);
        }
       // Consultar Rotações por Ação
       else if (strcmp((char*)rx_buffer, "GET_ROTARY_STEP") == 0) {
           sprintf(resposta, "Passos por Acao atuais: %lu\r\n", rotary_passos_por_acao);
           UART_Responder(resposta);
       }
      // Definir Rotações por Ação (Ex: SET_ROTARY_STEP 3)
       else if (strncmp((char*)rx_buffer, "SET_ROTARY_STEP ", 16) == 0) {
           uint32_t novo_passo = 0;
           if (sscanf((char*)rx_buffer, "SET_ROTARY_STEP %lu", &novo_passo) == 1 && novo_passo > 0) {
               rotary_passos_por_acao = novo_passo;
               sprintf(resposta, "Acao so ocorre a cada %lu cliques fisicos!\r\n", rotary_passos_por_acao);
           } else {
               sprintf(resposta, "Erro: O numero de passos tem de ser maior que 0!\r\n");
           }
          UART_Responder(resposta);
      }
      // Consultar a distancia do VL53L0X (uma leitura)
      else if (strcmp((char*)rx_buffer, "GET_DIST") == 0) {
          uint16_t d = VL53L0X_ReadRange_mm();
          if (d == VL53L0X_INVALID) {
              sprintf(resposta, "Distancia: --- (fora de gama / sem leitura)\r\n");
          } else {
              sprintf(resposta, "Distancia: %u mm\r\n", d);
          }
          UART_Responder(resposta);
      }
      // Ligar/desligar o streaming periodico da distancia (Ex: DIST_STREAM ON)
      else if (strncmp((char*)rx_buffer, "DIST_STREAM ", 12) == 0) {
          if (strcmp((char*)rx_buffer + 12, "ON") == 0) {
              dist_stream = true;
              sprintf(resposta, "Streaming de distancia LIGADO (200ms)\r\n");
          } else if (strcmp((char*)rx_buffer + 12, "OFF") == 0) {
              dist_stream = false;
              sprintf(resposta, "Streaming de distancia DESLIGADO\r\n");
          } else {
              sprintf(resposta, "Use: DIST_STREAM ON | DIST_STREAM OFF\r\n");
          }
          UART_Responder(resposta);
      }
      // Teste do OLED: desenha texto + caixa + ultima distancia
      else if (strcmp((char*)rx_buffer, "OLED_TEST") == 0) {
          uint16_t d = VL53L0X_ReadRange_mm();
          char linha[24];
          SSD1306_Clear();
          SSD1306_DrawString(20, 2,  "SISEM G11");
          SSD1306_DrawString(2, 18, "OLED 128X64 OK");
          if (d == VL53L0X_INVALID) sprintf(linha, "DIST: ---");
          else                      sprintf(linha, "DIST: %u MM", d);
          SSD1306_DrawString(2, 34, linha);
          SSD1306_FillRect(2, 50, 124, 10, 1);   // barra cheia em baixo
          SSD1306_Display();
          sprintf(resposta, "OLED atualizado.\r\n");
          UART_Responder(resposta);
      }
      // Teste do buzzer
      else if (strcmp((char*)rx_buffer, "BEEP") == 0) {
          Buzzer_Beep();
          UART_Responder("Beep!\r\n");
      }
      else if (strcmp((char*)rx_buffer, "JINGLE_START") == 0) {
          Buzzer_PlayStart();
          UART_Responder("Jingle: start\r\n");
      }
      else if (strcmp((char*)rx_buffer, "JINGLE_OVER") == 0) {
          Buzzer_PlayGameOver();
          UART_Responder("Jingle: game over\r\n");
      }
      else if (strcmp((char*)rx_buffer, "JINGLE_PB") == 0) {
          Buzzer_PlayNewPB();
          UART_Responder("Jingle: novo PB\r\n");
      }
      // ----- Modo de sistema (Medicao / Jogo) -----
      else if (strncmp((char*)rx_buffer, "MODE ", 5) == 0) {
          if (strcmp((char*)rx_buffer + 5, "GAME") == 0) {
              SystemMode_Set(MODO_JOGO);
              UART_Responder("Modo de sistema: JOGO\r\n");
          } else if (strcmp((char*)rx_buffer + 5, "MEAS") == 0) {
              SystemMode_Set(MODO_MEDICAO);
              UART_Responder("Modo de sistema: MEDICAO\r\n");
          } else {
              UART_Responder("Use: MODE GAME | MODE MEAS\r\n");
          }
      }
      else if (strcmp((char*)rx_buffer, "GET_MODE") == 0) {
          sprintf(resposta, "Modo de sistema: %s\r\n",
                  (modo_sistema == MODO_JOGO) ? "JOGO" : "MEDICAO");
          UART_Responder(resposta);
      }
      // ----- Limiar de presenca (VL53L0X) -----
      else if (strncmp((char*)rx_buffer, "SET_THRESHOLD ", 14) == 0) {
          uint32_t novo = 0;
          if (sscanf((char*)rx_buffer, "SET_THRESHOLD %lu", &novo) == 1 && novo > 0) {
              threshold_mm = (uint16_t)novo;
              sprintf(resposta, "Limiar de presenca: %u mm\r\n", threshold_mm);
          } else {
              sprintf(resposta, "Erro: Use SET_THRESHOLD <mm> (>0)\r\n");
          }
          UART_Responder(resposta);
      }
      else if (strcmp((char*)rx_buffer, "GET_THRESHOLD") == 0) {
          sprintf(resposta, "Limiar: %u mm | Presenca: %s\r\n",
                  threshold_mm, presenca ? "SIM" : "NAO");
          UART_Responder(resposta);
      }
      // ----- Estatisticas do jogo -----
      else if (strcmp((char*)rx_buffer, "GET_GAME") == 0) {
          sprintf(resposta, "Nivel: %s | Score: %ld | PB: %ld\r\n",
                  Game_GetDifficultyName(), Game_GetScore(), Game_GetPB());
          UART_Responder(resposta);
      }
      // ----- Dificuldade (so em Modo Jogo) -----
      else if (strncmp((char*)rx_buffer, "DIFF ", 5) == 0) {
          if (modo_sistema != MODO_JOGO) {
              UART_Responder("Disponivel apenas em Modo Jogo (envie MODE GAME)\r\n");
          } else {
              char *arg = (char*)rx_buffer + 5;
              int lvl = -1;
              if      (strcmp(arg, "EASY")   == 0) lvl = 0;
              else if (strcmp(arg, "NORMAL") == 0) lvl = 1;
              else if (strcmp(arg, "HARD")   == 0) lvl = 2;
              if (lvl < 0) {
                  UART_Responder("Use: DIFF EASY | NORMAL | HARD\r\n");
              } else {
                  Game_SetDifficulty((uint8_t)lvl);
                  sprintf(resposta, "Dificuldade: %s (ronda reiniciada)\r\n",
                          Game_GetDifficultyName());
                  UART_Responder(resposta);
              }
          }
      }
      // Teste do LCD: mostra distancia (linha 1) e temperatura (linha 2)
      else if (strcmp((char*)rx_buffer, "LCD_TEST") == 0) {
          char l1[24], l2[24];
          uint16_t d = VL53L0X_ReadRange_mm();
          int t_int = (int)temperatura_c;
          int t_dec = (int)((temperatura_c - t_int) * 10);
          if (d == VL53L0X_INVALID) sprintf(l1, "DIST: ---       ");
          else                      sprintf(l1, "DIST: %4u mm   ", d);
          sprintf(l2, "TEMP: %d.%d C    ", t_int, t_dec);
          LCD_Clear();
          LCD_PrintAt(0, 0, l1);
          LCD_PrintAt(0, 1, l2);
          UART_Responder("LCD atualizado.\r\n");
      }
      else if (strcmp((char*)rx_buffer, "SR_TEST") == 0) {
          Buzzer_Beep();
          UART_Responder("Shift registers: a correr padrao de teste...\r\n");
          ShiftReg_Test();
          UART_Responder("Shift registers: teste concluido.\r\n");
      }
    // Comando não reconhecido
    else {
        sprintf(resposta, "Comando desconhecido: %s\r\n", rx_buffer);
        UART_Responder(resposta);
    }

    // Limpa o estado da interface ativa para receber novamente
    uart_rx_reset(ativo);
}
