/*
 * vl53l0x.c
 *
 *  Driver minimo para o sensor ToF VL53L0X.
 *  Sequencia de init baseada na API ST (VL53L0X_DataInit / StaticInit /
 *  PerformRefCalibration) na sua forma compacta (estilo biblioteca Pololu).
 *
 *  Modo de operacao: medicao continua "back-to-back" (timing budget por defeito ~33ms).
 *  Leitura da distancia em mm a partir do registo RESULT_RANGE_STATUS + 10.
 */

#include "vl53l0x.h"
#include <string.h>

// ---------------------------------------------------------------------------
//  Registos relevantes do VL53L0X
// ---------------------------------------------------------------------------
#define REG_SYSRANGE_START                    0x00
#define REG_SYSTEM_SEQUENCE_CONFIG            0x01
#define REG_SYSTEM_INTERRUPT_CONFIG_GPIO      0x0A
#define REG_SYSTEM_INTERRUPT_CLEAR            0x0B
#define REG_RESULT_INTERRUPT_STATUS           0x13
#define REG_RESULT_RANGE_STATUS               0x14
#define REG_MSRC_CONFIG_CONTROL               0x60
#define REG_FINAL_RANGE_MIN_COUNT_RATE_LIMIT  0x44
#define REG_GLOBAL_CONFIG_SPAD_ENABLES_REF_0  0xB0
#define REG_DYNAMIC_SPAD_REF_EN_START_OFFSET  0x4F
#define REG_DYNAMIC_SPAD_NUM_REQUESTED_REF    0x4E
#define REG_GLOBAL_CONFIG_REF_EN_START_SELECT 0xB6
#define REG_GPIO_HV_MUX_ACTIVE_HIGH           0x84
#define REG_IDENTIFICATION_MODEL_ID           0xC0

// Stop variable lido no DataInit e reutilizado no arranque da medicao continua
static uint8_t s_stop_variable = 0;

// ---------------------------------------------------------------------------
//  Helpers I2C (bloqueantes, iguais ao padrao do AHT10 deste projeto)
// ---------------------------------------------------------------------------
static bool vl_write_reg(uint8_t reg, uint8_t value) {
    uint8_t buf[2] = { reg, value };
    return I2C_MASTER_Transmit(&I2C_MASTER_0, true, VL53L0X_ADDR, buf, 2, true)
           == I2C_MASTER_STATUS_SUCCESS;
}

static bool vl_write_reg16(uint8_t reg, uint16_t value) {
    uint8_t buf[3] = { reg, (uint8_t)(value >> 8), (uint8_t)(value & 0xFF) };
    return I2C_MASTER_Transmit(&I2C_MASTER_0, true, VL53L0X_ADDR, buf, 3, true)
           == I2C_MASTER_STATUS_SUCCESS;
}

static bool vl_write_multi(uint8_t reg, const uint8_t *src, uint8_t count) {
    uint8_t buf[8];
    if (count > sizeof(buf) - 1) return false;
    buf[0] = reg;
    memcpy(&buf[1], src, count);
    return I2C_MASTER_Transmit(&I2C_MASTER_0, true, VL53L0X_ADDR, buf, count + 1, true)
           == I2C_MASTER_STATUS_SUCCESS;
}

static uint8_t vl_read_reg(uint8_t reg) {
    uint8_t value = 0;
    // Escreve o endereco do registo SEM stop (repeated start), depois le
    I2C_MASTER_Transmit(&I2C_MASTER_0, true, VL53L0X_ADDR, &reg, 1, false);
    I2C_MASTER_Receive(&I2C_MASTER_0, true, VL53L0X_ADDR, &value, 1, true, true);
    return value;
}

static uint16_t vl_read_reg16(uint8_t reg) {
    uint8_t buf[2] = { 0, 0 };
    I2C_MASTER_Transmit(&I2C_MASTER_0, true, VL53L0X_ADDR, &reg, 1, false);
    I2C_MASTER_Receive(&I2C_MASTER_0, true, VL53L0X_ADDR, buf, 2, true, true);
    return ((uint16_t)buf[0] << 8) | buf[1];
}

static void vl_read_multi(uint8_t reg, uint8_t *dst, uint8_t count) {
    I2C_MASTER_Transmit(&I2C_MASTER_0, true, VL53L0X_ADDR, &reg, 1, false);
    I2C_MASTER_Receive(&I2C_MASTER_0, true, VL53L0X_ADDR, dst, count, true, true);
}

// ---------------------------------------------------------------------------
//  Tabela de "tuning settings" por defeito (sequencia fixa da API ST)
//  Pares (registo, valor).
// ---------------------------------------------------------------------------
static const uint8_t s_tuning[] = {
    0xFF,0x01, 0x00,0x00, 0xFF,0x00, 0x09,0x00, 0x10,0x00, 0x11,0x00,
    0x24,0x01, 0x25,0xFF, 0x75,0x00, 0xFF,0x01, 0x4E,0x2C, 0x48,0x00,
    0x30,0x20, 0xFF,0x00, 0x30,0x09, 0x54,0x00, 0x31,0x04, 0x32,0x03,
    0x40,0x83, 0x46,0x25, 0x60,0x00, 0x27,0x00, 0x50,0x06, 0x51,0x00,
    0x52,0x96, 0x56,0x08, 0x57,0x30, 0x61,0x00, 0x62,0x00, 0x64,0x00,
    0x65,0x00, 0x66,0xA0, 0xFF,0x01, 0x22,0x32, 0x47,0x14, 0x49,0xFF,
    0x4A,0x00, 0xFF,0x00, 0x7A,0x0A, 0x7B,0x00, 0x78,0x21, 0xFF,0x01,
    0x23,0x34, 0x42,0x00, 0x44,0xFF, 0x45,0x26, 0x46,0x05, 0x40,0x40,
    0x0E,0x06, 0x20,0x1A, 0x43,0x40, 0xFF,0x00, 0x34,0x03, 0x35,0x44,
    0xFF,0x01, 0x31,0x04, 0x4B,0x09, 0x4C,0x05, 0x4D,0x04, 0xFF,0x00,
    0x44,0x00, 0x45,0x20, 0x47,0x08, 0x48,0x28, 0x67,0x00, 0x70,0x04,
    0x71,0x01, 0x72,0xFE, 0x76,0x00, 0x77,0x00, 0xFF,0x01, 0x0D,0x01,
    0xFF,0x00, 0x80,0x01, 0x01,0xF8, 0xFF,0x01, 0x8E,0x01, 0x00,0x01,
    0xFF,0x00, 0x80,0x00
};

// ---------------------------------------------------------------------------
//  Leitura da info de SPAD (numero e tipo) - necessario para setReferenceSpads
// ---------------------------------------------------------------------------
static bool vl_get_spad_info(uint8_t *count, bool *type_is_aperture) {
    uint8_t tmp;
    uint32_t timeout;

    vl_write_reg(0x80, 0x01);
    vl_write_reg(0xFF, 0x01);
    vl_write_reg(0x00, 0x00);

    vl_write_reg(0xFF, 0x06);
    vl_write_reg(0x83, vl_read_reg(0x83) | 0x04);
    vl_write_reg(0xFF, 0x07);
    vl_write_reg(0x81, 0x01);

    vl_write_reg(0x80, 0x01);

    vl_write_reg(0x94, 0x6B);
    vl_write_reg(0x83, 0x00);

    timeout = 0;
    while (vl_read_reg(0x83) == 0x00) {
        if (++timeout > 100000U) return false;
    }
    vl_write_reg(0x83, 0x01);
    tmp = vl_read_reg(0x92);

    *count = tmp & 0x7F;
    *type_is_aperture = (tmp >> 7) & 0x01;

    vl_write_reg(0x81, 0x00);
    vl_write_reg(0xFF, 0x06);
    vl_write_reg(0x83, vl_read_reg(0x83) & ~0x04);
    vl_write_reg(0xFF, 0x01);
    vl_write_reg(0x00, 0x01);

    vl_write_reg(0xFF, 0x00);
    vl_write_reg(0x80, 0x00);

    return true;
}

// Calibracao de referencia (VHV ou Phase)
static bool vl_single_ref_calibration(uint8_t vhv_init_byte) {
    uint32_t timeout = 0;
    vl_write_reg(REG_SYSRANGE_START, 0x01 | vhv_init_byte);

    while ((vl_read_reg(REG_RESULT_INTERRUPT_STATUS) & 0x07) == 0) {
        if (++timeout > 200000U) return false;
    }
    vl_write_reg(REG_SYSTEM_INTERRUPT_CLEAR, 0x01);
    vl_write_reg(REG_SYSRANGE_START, 0x00);
    return true;
}

// ---------------------------------------------------------------------------
//  Inicializacao
// ---------------------------------------------------------------------------
bool VL53L0X_Init(void) {
    // Verifica a presenca do sensor (Model ID deve ser 0xEE)
    if (vl_read_reg(REG_IDENTIFICATION_MODEL_ID) != 0xEE) {
        return false;
    }

    // --- VL53L0X_DataInit ---
    // Modo 2.8V para os I/O
    vl_write_reg(0x89, vl_read_reg(0x89) | 0x01);

    // "Set I2C standard mode" + leitura do stop variable
    vl_write_reg(0x88, 0x00);
    vl_write_reg(0x80, 0x01);
    vl_write_reg(0xFF, 0x01);
    vl_write_reg(0x00, 0x00);
    s_stop_variable = vl_read_reg(0x91);
    vl_write_reg(0x00, 0x01);
    vl_write_reg(0xFF, 0x00);
    vl_write_reg(0x80, 0x00);

    // Desliga os limites SIGNAL_RATE_MSRC e SIGNAL_RATE_PRE_RANGE
    vl_write_reg(REG_MSRC_CONFIG_CONTROL, vl_read_reg(REG_MSRC_CONFIG_CONTROL) | 0x12);

    // Limite de signal rate da final range = 0.25 MCPS -> 0.25 * 2^7 = 32
    vl_write_reg16(REG_FINAL_RANGE_MIN_COUNT_RATE_LIMIT, 32);

    vl_write_reg(REG_SYSTEM_SEQUENCE_CONFIG, 0xFF);

    // --- VL53L0X_StaticInit: SPADs de referencia ---
    uint8_t spad_count = 0;
    bool spad_is_aperture = false;
    if (!vl_get_spad_info(&spad_count, &spad_is_aperture)) {
        return false;
    }

    uint8_t ref_spad_map[6];
    vl_read_multi(REG_GLOBAL_CONFIG_SPAD_ENABLES_REF_0, ref_spad_map, 6);

    vl_write_reg(0xFF, 0x01);
    vl_write_reg(REG_DYNAMIC_SPAD_REF_EN_START_OFFSET, 0x00);
    vl_write_reg(REG_DYNAMIC_SPAD_NUM_REQUESTED_REF, 0x2C);
    vl_write_reg(0xFF, 0x00);
    vl_write_reg(REG_GLOBAL_CONFIG_REF_EN_START_SELECT, 0xB4);

    uint8_t first_spad = spad_is_aperture ? 12 : 0;
    uint8_t spads_enabled = 0;
    for (uint8_t i = 0; i < 48; i++) {
        if (i < first_spad || spads_enabled == spad_count) {
            ref_spad_map[i / 8] &= ~(1 << (i % 8));
        } else if ((ref_spad_map[i / 8] >> (i % 8)) & 0x1) {
            spads_enabled++;
        }
    }
    vl_write_multi(REG_GLOBAL_CONFIG_SPAD_ENABLES_REF_0, ref_spad_map, 6);

    // --- Carregar tuning settings por defeito ---
    for (uint16_t i = 0; i < sizeof(s_tuning); i += 2) {
        vl_write_reg(s_tuning[i], s_tuning[i + 1]);
    }

    // --- Configuracao da interrupcao "dados prontos" (data ready) ---
    vl_write_reg(REG_SYSTEM_INTERRUPT_CONFIG_GPIO, 0x04);
    vl_write_reg(REG_GPIO_HV_MUX_ACTIVE_HIGH, vl_read_reg(REG_GPIO_HV_MUX_ACTIVE_HIGH) & ~0x10);
    vl_write_reg(REG_SYSTEM_INTERRUPT_CLEAR, 0x01);

    // Sequencia de medicao
    vl_write_reg(REG_SYSTEM_SEQUENCE_CONFIG, 0xE8);

    // --- VL53L0X_PerformRefCalibration ---
    vl_write_reg(REG_SYSTEM_SEQUENCE_CONFIG, 0x01);
    if (!vl_single_ref_calibration(0x40)) return false;   // VHV
    vl_write_reg(REG_SYSTEM_SEQUENCE_CONFIG, 0x02);
    if (!vl_single_ref_calibration(0x00)) return false;   // Phase
    vl_write_reg(REG_SYSTEM_SEQUENCE_CONFIG, 0xE8);        // restaura

    // --- Arranque do modo continuo "back-to-back" ---
    vl_write_reg(0x80, 0x01);
    vl_write_reg(0xFF, 0x01);
    vl_write_reg(0x00, 0x00);
    vl_write_reg(0x91, s_stop_variable);
    vl_write_reg(0x00, 0x01);
    vl_write_reg(0xFF, 0x00);
    vl_write_reg(0x80, 0x00);

    vl_write_reg(REG_SYSRANGE_START, 0x02);   // continuous back-to-back

    return true;
}

// ---------------------------------------------------------------------------
//  Leituras
// ---------------------------------------------------------------------------
bool VL53L0X_RangeReady(void) {
    return (vl_read_reg(REG_RESULT_INTERRUPT_STATUS) & 0x07) != 0;
}

uint16_t VL53L0X_GetRange_mm(void) {
    // RESULT_RANGE_STATUS + 10 contem a distancia (2 bytes, big-endian)
    uint16_t range = vl_read_reg16(REG_RESULT_RANGE_STATUS + 10);
    vl_write_reg(REG_SYSTEM_INTERRUPT_CLEAR, 0x01);

    // Fora de gama: o sensor devolve ~8190/8191 -> considera invalido
    if (range >= 8000) {
        return VL53L0X_INVALID;
    }
    return range;
}

uint16_t VL53L0X_ReadRange_mm(void) {
    uint32_t timeout = 0;
    while (!VL53L0X_RangeReady()) {
        if (++timeout > 300000U) {
            return VL53L0X_INVALID;
        }
    }
    return VL53L0X_GetRange_mm();
}
