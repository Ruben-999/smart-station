#include "can_handler.h"
#include <string.h>

// variáveis globais do AHT10
extern volatile float temperatura_c;
extern volatile float humidade_rh;


// Função Transmissão
void can_transmit(uint16_t id, uint8_t *data, uint8_t length) {
    XMC_CAN_MO_t *MO_Ptr;
    const CAN_NODE_t *HandlePtr1 = &CAN_NODE_0;
    CAN_NODE_STATUS_t mo_tranmit_status;
    CAN_NODE_STATUS_t status;

    // APONTAMOS PARA O LMO_01 (Índice 0) que é o Tx
    MO_Ptr = HandlePtr1->lmobj_ptr[0]->mo_ptr;

    MO_Ptr->can_data_length = length;
    MO_Ptr->can_identifier = id;

    MO_Ptr->can_data[0] = data[0] + (data[1]<<8) + (data[2]<<16) + (data[3]<<24);
    MO_Ptr->can_data[1] = data[4] + (data[5]<<8) + (data[6]<<16) + (data[7]<<24);

    CAN_NODE_MO_Init(HandlePtr1->lmobj_ptr[0]);
    mo_tranmit_status = CAN_NODE_MO_Transmit(HandlePtr1->lmobj_ptr[0]);

    if (mo_tranmit_status == CAN_NODE_STATUS_SUCCESS) {
        status = CAN_NODE_MO_GetStatus(HandlePtr1->lmobj_ptr[0]);
        if (status & XMC_CAN_MO_STATUS_TX_PENDING) {
            XMC_CAN_MO_ResetStatus(MO_Ptr, XMC_CAN_MO_RESET_STATUS_TX_PENDING);
        }
    }
}


// Função de Processamento
void CAN_Processar_Transmissao(void) {
    uint8_t payload_can[8] = {0};

    // Aplica a fórmula inversa do DBC para obter o valor RAW
    // Temp: (Valor - (-55)) / 0.1 -> (Valor + 55) * 10
    uint32_t temp_raw = (uint32_t)((temperatura_c + 55.0f) * 10.0f);

    // Hum: (Valor - 0) / 0.1 -> Valor * 10
    uint32_t hum_raw = (uint32_t)(humidade_rh * 10.0f);

    // Empacotar os bytes em formato Intel (Little-Endian)
    // Temperatura (Bytes 0 a 3)
    payload_can[0] = (uint8_t)(temp_raw & 0xFF);
    payload_can[1] = (uint8_t)((temp_raw >> 8) & 0xFF);
    payload_can[2] = (uint8_t)((temp_raw >> 16) & 0xFF);
    payload_can[3] = (uint8_t)((temp_raw >> 24) & 0xFF);

    // Humidade (Bytes 4 a 7)
    payload_can[4] = (uint8_t)(hum_raw & 0xFF);
    payload_can[5] = (uint8_t)((hum_raw >> 8) & 0xFF);
    payload_can[6] = (uint8_t)((hum_raw >> 16) & 0xFF);
    payload_can[7] = (uint8_t)((hum_raw >> 24) & 0xFF);

    // Envia a mensagem final para o barramento (AHT10 -> 0x4C1, DLC=8)
    can_transmit(CAN_ID_AHT10, payload_can, 8);
}


// ===========================================================================
//  Envios por topico (multi-ID). Nota: can_transmit le SEMPRE 8 bytes do
//  payload, por isso usar sempre buffers de 8 bytes (mesmo com DLC menor).
// ===========================================================================
static void pack_u16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

// 0x4C2 (VL53LO): Dist(2) + Threshold(2) + Presenca(1)
void CAN_Send_Sens(uint16_t dist, uint16_t th, uint8_t pres) {
    uint8_t p[8] = {0};
    pack_u16(&p[0], dist);
    pack_u16(&p[2], th);
    p[4] = pres;
    can_transmit(CAN_ID_SENS, p, 5);
}

// 0x4C3 (ADC): valor do potenciometro
void CAN_Send_Adc(uint16_t adc) {
    uint8_t p[8] = {0};
    pack_u16(&p[0], adc);
    can_transmit(CAN_ID_ADC, p, 2);
}

// 0x4C4: Counter(2, signed) + Passos(2)
void CAN_Send_Rotary(int32_t counter, uint32_t passos) {
    uint8_t p[8] = {0};
    pack_u16(&p[0], (uint16_t)counter);
    pack_u16(&p[2], (uint16_t)passos);
    can_transmit(CAN_ID_ROTARY, p, 4);
}

// 0x4C4: Score(2) + PB(2) + Dificuldade(1)  [0=BRISA 1=NORMAL 2=FURACAO]
void CAN_Send_Game(int32_t score, int32_t pb, uint8_t diff) {
    uint8_t p[8] = {0};
    pack_u16(&p[0], (uint16_t)score);
    pack_u16(&p[2], (uint16_t)pb);
    p[4] = diff;
    can_transmit(CAN_ID_GAME, p, 5);
}

// 0x4C5: Modo comunicacao (0=USB, 1=BT)
void CAN_Send_Comm(uint8_t mode) {
    uint8_t p[8] = {0};
    p[0] = mode;
    can_transmit(CAN_ID_COMM, p, 1);
}

// 0x4C7 (LDR): LDR_Raw(2) + Indice(1) 0..9
void CAN_Send_Ldr(uint16_t raw, uint8_t indice) {
    uint8_t p[8] = {0};
    pack_u16(&p[0], raw);
    p[2] = indice;
    can_transmit(CAN_ID_LDR, p, 3);
}

// 0x4C8 (LEDBAR): NumLeds(1) 0..10 + Status(1) 0=SEGURO/1=PERIGO
void CAN_Send_Ledbar(uint8_t numleds, uint8_t status) {
    uint8_t p[8] = {0};
    p[0] = numleds;
    p[1] = status;
    can_transmit(CAN_ID_LEDBAR, p, 2);
}



volatile uint32_t can_id_filtro = 0x00; // O ID que o utilizador escolhe na UART
volatile bool flag_can_rx_ready = false;
volatile float can_rx_temp = 0.0;
volatile float can_rx_hum = 0.0;


//Função de Receção e Parsing CAN (Interrupção)
void CAN_A_RX(void) {
    CAN_NODE_STATUS_t receive_status;
    CAN_NODE_STATUS_t status;
    XMC_CAN_MO_t *MO_Ptr;

    const CAN_NODE_t *HandlePtr1 = &CAN_NODE_0;
    MO_Ptr = HandlePtr1->lmobj_ptr[1]->mo_ptr; // Objeto de RX (LMO_02)

    status = CAN_NODE_MO_GetStatus(HandlePtr1->lmobj_ptr[1]);

    if (status & XMC_CAN_MO_STATUS_RX_PENDING) {
        XMC_CAN_MO_ResetStatus(MO_Ptr, XMC_CAN_MO_RESET_STATUS_RX_PENDING);
        receive_status = CAN_NODE_MO_Receive(HandlePtr1->lmobj_ptr[1]);

        if (receive_status == CAN_NODE_STATUS_SUCCESS) {
            uint32_t id_recebido = MO_Ptr->can_identifier;

            // FILTRAR O ID
            // Só faz parsing se o ID for igual ao que pedimos na UART
            if (can_id_filtro != 0 && id_recebido == can_id_filtro) {

                uint8_t dados_recebidos[8] = {0};
                memcpy(dados_recebidos, &MO_Ptr->can_data[0], 4);
                memcpy(dados_recebidos + 4, &MO_Ptr->can_data[1], 4);

                // PARSING (Norma DBC)
                // Reconstruir os inteiros de 32-bits (Intel / Little-Endian)
                uint32_t temp_raw_rx = dados_recebidos[0] | (dados_recebidos[1] << 8) | (dados_recebidos[2] << 16) | (dados_recebidos[3] << 24);
                uint32_t hum_raw_rx = dados_recebidos[4] | (dados_recebidos[5] << 8) | (dados_recebidos[6] << 16) | (dados_recebidos[7] << 24);

                // Aplicar a fórmula do DBC: Fisico = (Raw * Factor) + Offset
                can_rx_temp = ((float)temp_raw_rx * 0.1f) - 55.0f;
                can_rx_hum = ((float)hum_raw_rx * 0.1f);

                // Avisa o main que há dados prontos para a UART/Bluetooth!
                 flag_can_rx_ready = true;
            }
        }
    }
}
