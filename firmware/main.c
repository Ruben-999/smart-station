/*
 * main.c
 *
 *  Created on: 2026 Feb 25 09:58:01
 *  Author: Ruben
 */




#include "DAVE.h"                 //Declarations from DAVE Code Generation (includes SFR declaration)
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "uart_handler.h"
#include "can_handler.h"
#include "aht10_sensor.h"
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
#include "buzzer_ativo.h"
#include "radar.h"
#include "ldr.h"

volatile bool isblinking = true;
volatile bool reset_relogio_micrium = false;
volatile uint16_t valor_adc = 0;
volatile uint16_t valor_ldr = 0;          // ultimo valor ADC do LDR (Channel_B)
volatile uint32_t cadencia_ms = 500;

// Contadores de software
volatile uint32_t contador_blink = 0;
volatile uint32_t contador_segundos = 0;
volatile uint32_t system_ms = 0;   // contador livre de ms (usado por delays, ex: LCD)

//Sensor AHT10
//volatile float temperatura_c = 0.0;
//volatile float humidade_rh = 0.0;

volatile bool flag_iniciar_medicao = false;
volatile bool flag_ler_sensor = false;
volatile uint32_t contador_sensor = 0;

// Seletor de comunicacao (2o botao)
volatile bool flag_modo_mudou = false;

// VL53L0X (sensor de distancia)
volatile bool dist_stream = false;        // streaming periodico ligado/desligado (comando DIST_STREAM)
volatile bool flag_dist = false;          // pedir nova impressao de distancia
volatile uint32_t contador_dist = 0;
volatile uint16_t distancia_mm = 0;       // ultima distancia valida lida

// Frame do sistema (jogo / painel medicao) ~20 FPS
volatile bool flag_frame = false;
volatile uint32_t contador_frame = 0;

// Scheduler CAN por topico
volatile bool flag_can_sens = false;
volatile uint32_t contador_can_sens = 0;
volatile bool flag_can_adc = false;
volatile uint32_t contador_can_adc = 0;
volatile bool flag_can_rotary = false;
volatile uint32_t contador_can_rotary = 0;
volatile bool flag_can_ledbar = false;
volatile uint32_t contador_can_ledbar = 0;
volatile bool flag_can_ldr = false;
volatile uint32_t contador_can_ldr = 0;

//CAN
volatile bool flag_enviar_can = false;
volatile uint32_t contador_can = 0;
extern volatile bool flag_can_rx_ready;
extern volatile float can_rx_temp;
extern volatile float can_rx_hum;

void handle_timer(void);
void AHT10_Init(void);

int main(void)
{
  DAVE_STATUS_t status;
  status = DAVE_Init();

  if (status != DAVE_STATUS_SUCCESS)
  {
    XMC_DEBUG("DAVE APPs initialization failed\n");
    while(1U){}
  }

  uint8_t Data[] = "SISEM - GRUPO 11\r\nRuben Remelhe\r\nTiago Caetano\r\n";
  // Banner enviado para AMBAS as interfaces (USB/Docklight e HC-05/Bluetooth)
  UART_Transmit(&UART_0, Data, sizeof(Data)-1);
  UART_Transmit(&UART_1, Data, sizeof(Data)-1);

  Iniciar_Rececao_UART();
  AHT10_Init();

  // Inicializa o sensor de distancia VL53L0X e reporta em ambas as interfaces
  if (VL53L0X_Init()) {
      UART_EnviarPara(COMM_USB, "VL53L0X: init OK (modo continuo)\r\n");
      UART_EnviarPara(COMM_BT,  "VL53L0X: init OK (modo continuo)\r\n");
  } else {
      UART_EnviarPara(COMM_USB, "VL53L0X: FALHOU init (verificar ligacoes I2C / XSHUT)\r\n");
      UART_EnviarPara(COMM_BT,  "VL53L0X: FALHOU init (verificar ligacoes I2C / XSHUT)\r\n");
  }

  // Buzzer + OLED
  Buzzer_Init();
  SSD1306_Init();
  // Splash inicial no OLED
  SSD1306_Clear();
  SSD1306_DrawString(28, 8,  "SISEM G11");
  SSD1306_DrawString(16, 28, "FLAPPY TOF");
  SSD1306_DrawString(10, 48, "VL53L0X READY");
  SSD1306_Display();

  // LCD I2C (PCF8574 @ 0x27)
  LCD_Init();
  LCD_PrintAt(0, 0, "SISEM GRUPO 11");
  LCD_PrintAt(0, 1, "LCD I2C OK");

  // Shift registers (4x 74HC595) - limpa todas as saidas
  ShiftReg_Init();
  // Buzzer ativo (alarme de proximidade) - silencio inicial
  BuzzerAtivo_Init();

  while(1U)
  {
       Processar_Comando();

       // Troca de interface (2o botao): notifica AMBAS as interfaces + CAN
       if (flag_modo_mudou) {
           flag_modo_mudou = false;
           UART_NotificarModo();
           CAN_Send_Comm((uint8_t)modo_comunicacao);   // 0x4C5 (0=USB, 1=BT)
       }

       // Frame do sistema (jogo ou painel de medicao) ~20 FPS
       if (flag_frame) {
           flag_frame = false;
           SystemMode_Frame();
       }

       // VL53L0X - streaming de texto da distancia (so em Modo Medicao)
       if (flag_dist) {
           flag_dist = false;
           if (dist_stream && modo_sistema == MODO_MEDICAO) {
               char msg_dist[48];
               // usa a ultima distancia valida ja atualizada pelo frame (nao bloqueia)
               sprintf(msg_dist, "Distancia: %u mm | Presenca: %s\r\n",
                       distancia_mm, presenca ? "SIM" : "NAO");
               UART_Responder(msg_dist);
           }
       }

       // CAN por topico (telemetria)
       if (flag_can_sens) {
           flag_can_sens = false;
           CAN_Send_Sens(distancia_mm, threshold_mm, presenca ? 1 : 0);   // 0x4C2 VL53LO
       }
       if (flag_can_adc) {
           flag_can_adc = false;
           CAN_Send_Adc(valor_adc);                                       // 0x4C3 ADC
       }
       if (flag_can_rotary) {
           flag_can_rotary = false;
           CAN_Send_Rotary(rotary_contador, rotary_passos_por_acao);
       }
       if (flag_can_ledbar) {
           flag_can_ledbar = false;
           if (modo_sistema == MODO_MEDICAO) {
               CAN_Send_Ledbar(Radar_GetLeds(), Radar_GetDanger() ? 1 : 0);   // 0x4C8
           }
       }
       if (flag_can_ldr) {
           flag_can_ldr = false;
           CAN_Send_Ldr(valor_ldr, LDR_IndexFromRaw(valor_ldr));              // 0x4C7
       }

       // AHT10
       if (flag_iniciar_medicao) {
           flag_iniciar_medicao = false;
           AHT10_Pedir_Medicao();
       }

       if (flag_ler_sensor) {
           flag_ler_sensor = false;
           AHT10_Ler_Dados();
        }

       // CAN
       if (flag_enviar_can) {
    	   flag_enviar_can = false;
           CAN_Processar_Transmissao();
       }

       // IMPRESSÃO DOS DADOS RECEBIDOS DO CAN RX
       if (flag_can_rx_ready) {
          flag_can_rx_ready = false;
          char msg_can[80];

          //imprimir os Floats
          int t_int = (int)can_rx_temp;
          int t_dec = (int)((can_rx_temp - t_int) * 100);
          int h_int = (int)can_rx_hum;
          int h_dec = (int)((can_rx_hum - h_int) * 100);

          sprintf(msg_can, "[CAN RX] ID Visto! Temp: %d.%02d C | Hum: %d.%02d %%\r\n", t_int, t_dec, h_int, h_dec);
          UART_Responder(msg_can);  // respeita a interface ativa (USB ou BT)
     }
}

}


uint32_t estado_pino;
void interrupcao_periodica(void){

		system_ms++;         // contador livre de milissegundos
		Rotary_Processar_1ms();
		Buzzer_Tick_1ms();        // sequenciador de notas do buzzer passivo
		BuzzerAtivo_Tick_1ms();   // padrao do buzzer ativo (alarme)

		// Lógica do LED (Blinking)
	    contador_blink++;
	    if (contador_blink >= cadencia_ms) {
	        if (isblinking) {
	            DIGITAL_IO_ToggleOutput(&LED_ON_BOARD);
	        }
	        estado_pino = DIGITAL_IO_GetInput(&LED_ON_BOARD);

	        // Ler o ADC apenas quando o LED pisca para não sobrecarregar
	        ADC_MEASUREMENT_StartConversion(&ADC_MEASUREMENT_0);
	        valor_adc = ADC_MEASUREMENT_GetResult(&ADC_MEASUREMENT_Channel_A);
	        valor_ldr = ADC_MEASUREMENT_GetResult(&ADC_MEASUREMENT_Channel_B);   // LDR

	        contador_blink = 0; // Reinicia a contagem do LED
	    }

	    // Lógica do Sensor AHT10
	    contador_sensor++;
	    if (contador_sensor == 1000) { // A cada 1 segundo (1000ms), pede para medir
            flag_iniciar_medicao = true;
	    }
	    else if (contador_sensor == 1080) { // 80ms depois do pedido, manda ler os dados! (valor expecificado no datasheet)
            flag_ler_sensor = true;
	        contador_sensor = 0; // Reinicia o ciclo
	    }

	    // Lógica de Transmissão CAN
	    contador_can++;
	    if (contador_can >= 500) { // Dispara a cada 500ms
            flag_enviar_can = true;
            contador_can = 0;
        }

	    // Lógica do streaming de distância (VL53L0X) - a cada 200ms
	    contador_dist++;
	    if (contador_dist >= 200) {
	        flag_dist = true;
	        contador_dist = 0;
	    }

	    // Frame do sistema (jogo / painel) - a cada 50ms (~20 FPS)
	    contador_frame++;
	    if (contador_frame >= 50) {
	        flag_frame = true;
	        contador_frame = 0;
	    }

	    // CAN VL53LO (dist+limiar+presenca) - a cada 200ms
	    contador_can_sens++;
	    if (contador_can_sens >= 200) {
	        flag_can_sens = true;
	        contador_can_sens = 0;
	    }

	    // CAN ADC (potenciometro) - a cada 500ms
	    contador_can_adc++;
	    if (contador_can_adc >= 500) {
	        flag_can_adc = true;
	        contador_can_adc = 0;
	    }

	    // CAN ROTARY (counter+passos) - a cada 500ms
	    contador_can_rotary++;
	    if (contador_can_rotary >= 500) {
	        flag_can_rotary = true;
	        contador_can_rotary = 0;
	    }

	    // CAN LEDBAR (nleds+status) - a cada 200ms
	    contador_can_ledbar++;
	    if (contador_can_ledbar >= 200) {
	        flag_can_ledbar = true;
	        contador_can_ledbar = 0;
	    }

	    // CAN LDR (raw+indice) - a cada 500ms
	    contador_can_ldr++;
	    if (contador_can_ldr >= 500) {
	        flag_can_ldr = true;
	        contador_can_ldr = 0;
	    }

	    // Lógica do Relógio (Garante 1 segundo exato)
	    contador_segundos++;
	    if (contador_segundos >= 1000) {
	    	RTC_Atualizar();
	        contador_segundos = 0;
	    }

	    // Verifica se o Micrium dá reset
	    if (reset_relogio_micrium == true) {
	        RTC_Reset();
	        reset_relogio_micrium = false;
	    }
	}

void Button_ISRHandler(void){
    // Inverte o estado lógico de blinking
    isblinking = !isblinking;

    // Se mudou para o "modo ON", forçamos o LED a ir para HIGH
    if (!isblinking) {
        DIGITAL_IO_SetOutputHigh(&LED_ON_BOARD);
    }
}

// 2o botao fisico: seletor da interface de comunicacao (USB/Docklight <-> HC-05/Bluetooth).
// Ligar no DAVE como handler da interrupcao externa (PIN_INTERRUPT_1) deste botao.
// A ISR apenas troca o modo e marca a flag; a notificacao (UART) e feita no main loop
// para nao transmitir de dentro da interrupcao.
void Button_Comm_ISRHandler(void){
    modo_comunicacao = (modo_comunicacao == COMM_USB) ? COMM_BT : COMM_USB;
    flag_modo_mudou = true;

    // Beep curto a sinalizar a troca de interface
    Buzzer_Beep();
}
