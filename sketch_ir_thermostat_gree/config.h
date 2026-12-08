#pragma once
// Configuração do Termostato IR (Gree). Ajuste aqui pinos e parâmetros.

// ---------------- Pinos ----------------
#define PIN_SDA        21   // OLED
#define PIN_SCL        22   // OLED
#define PIN_IR_TX       4   // base do transistor do LED IR (via 1 kΩ)
#define PIN_IR_RX      14   // saída do TSOP38238 (captar o controle original)
#define PIN_ONEWIRE    13   // DQ do DS18B20 (pull-up de 4,7 kΩ para 3V3)
#define PIN_BTN_MAIS   25   // limite +0,5 °C   (botão para GND, INPUT_PULLUP)
#define PIN_BTN_MENOS  26   // limite -0,5 °C
#define PIN_BTN_MODO   27   // toque: auto on/off · segurar 2 s: liga/desliga manual

// ---------------- OLED ----------------
#define OLED_LARGURA   128
#define OLED_ALTURA     64
#define OLED_ENDERECO 0x3C

// ---------------- Controle ----------------
#define LIMITE_PADRAO_C        24.0f      // usado só na primeira vez (depois vem da NVS)
#define HISTERESE_C             0.5f      // liga > limite+0,5 · desliga < limite-0,5
#define INTERVALO_MIN_MS   180000UL       // 3 min entre comandos (protege o compressor)
#define FALHA_SENSOR_MS    300000UL       // 5 min sem leitura válida -> desliga o AC

// ---------------- Ar-condicionado Gree ----------------
// Modelo do protocolo (gree_ac_remote_model_t): 1 = YAW1F, 2 = YBOFB, 3 = YX1FSF.
// Descubra com tools/ir_dump (linha "Model:" da descrição). Também dá para trocar
// pelo dashboard (POST /api/model), e o valor fica salvo na NVS.
#define GREE_MODELO_PADRAO      1
// Ventilação usada ao ligar: 0 = auto, 1 = mín, 2 = méd, 3 = máx.
#define GREE_VENTILADOR         0

// ---------------- Tempos ----------------
#define WIFI_RETRY_MS        10000UL
#define LEITURA_SENSOR_MS     2000UL   // DS18B20 12 bits leva ~750 ms por conversão
#define CONVERSAO_DS18B20_MS   800UL
#define FRAME_MS               250UL
#define ECO_IR_MS              600UL   // ignora o próprio sinal captado pelo receptor
#define SEGURAR_MODO_MS       2000UL
