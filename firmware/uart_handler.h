/*
 * uart_handler.h
 *
 *  Created on: Mar 18, 2026
 *      Author: Ruben
 */

#ifndef UART_HANDLER_H_
#define UART_HANDLER_H_

#include "DAVE.h"

// Interface de comunicacao ativa (selecionada pelo botao fisico)
typedef enum {
    COMM_USB = 0,   // Docklight via UART_0 (USB, 19200)
    COMM_BT  = 1    // Serial Bluetooth Terminal via UART_1 (HC-05, 9600)
} comm_mode_t;

// Modo de comunicacao atual. Default: USB/Docklight.
extern volatile comm_mode_t modo_comunicacao;

// API publica
void Iniciar_Rececao_UART(void);   // Arranca RX nas DUAS UARTs
void Processar_Comando(void);      // Processa o comando da interface ATIVA
void UART_Responder(const char *msg); // Envia texto para a interface ATIVA
void UART_EnviarPara(comm_mode_t alvo, const char *msg); // Envia para uma interface especifica
void UART_NotificarModo(void);     // Notifica AMBAS as interfaces do modo atual (chamar apos troca)

// Callbacks de rececao (ligar no DAVE como handlers dos eventos "Receive")
void uart_rx_isr(void);    // UART_0 (USB / Docklight)
void uart1_rx_isr(void);   // UART_1 (HC-05 / Bluetooth)

#endif /* UART_HANDLER_H_ */
