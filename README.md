<div align="center">

# 🌡️ IR Thermostat Gree

**Termostato inteligente com ESP32: mede a temperatura do ambiente com um DS18B20 e liga/desliga o ar-condicionado Gree por infravermelho, com histerese, proteção do compressor e dashboard web**

[![Arduino](https://img.shields.io/badge/Arduino-ESP32-00979D?style=for-the-badge&logo=Arduino&logoColor=white)](https://www.arduino.cc/)
[![C++](https://img.shields.io/badge/C%2B%2B-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white)](https://isocpp.org/)
[![CI](https://github.com/Grolla05/ESP32-IR-Thermostat-Gree/actions/workflows/ci.yml/badge.svg)](https://github.com/Grolla05/ESP32-IR-Thermostat-Gree/actions/workflows/ci.yml)
[![MIT License](https://img.shields.io/badge/License-MIT-green.svg?style=for-the-badge)](https://choosealicense.com/licenses/mit/)

</div>

---

> **Status:** 🟡 software pronto, hardware pendente. Firmware, ferramenta de captura IR, esquemático e **58 testes automatizados** da lógica estão prontos, e o CI compila o firmware para ESP32 a cada push. **Falta:** comprar as 3 peças que ainda não estão no estoque (**receptor TSOP38238, LED IR 940 nm e sensor DS18B20**, ver [`MATERIALS.md`](MATERIALS.md)), montar o circuito com base no esquemático LTspice e testar com o ar-condicionado real.

## 📋 Descrição

O **IR Thermostat Gree** é a evolução do meu [**Thermostat**](https://github.com/Grolla05/Thermostat) feito em Arduino. Lá, um potenciômetro simulava o sensor e o "atuador" era um alarme sonoro; aqui o ESP32 lê um **sensor digital DS18B20** de verdade e **comanda o ar-condicionado Gree por infravermelho**, como se fosse o controle remoto, para manter o ambiente perto do limite escolhido.

O controle usa **histerese de ±0,5 °C**: no modo resfriar o AC liga quando a temperatura passa de `limite + 0,5 °C` e desliga quando cai abaixo de `limite − 0,5 °C`. Entre os dois, nada muda, o que evita liga/desliga a cada décimo de grau. Além disso existe um **tempo mínimo de 3 min entre comandos**, que vale também para os comandos manuais, para proteger o compressor.

O ar-condicionado não responde ao ESP32 (é **malha aberta**), então o firmware guarda o **estado suposto** do aparelho: o último comando que enviou. Um **receptor IR** ao lado do ESP32 escuta o controle original e atualiza esse estado quando alguém liga ou desliga o AC pelo controle.

O limite é ajustável por **três botões** e por um **dashboard web** servido pelo próprio ESP32 (`http://termostato.local`), que também expõe uma API JSON (`/api/state`). A OLED mostra a temperatura, o limite e o último comando.

---

## ⚙️ Componentes Utilizados

A lista completa, com o que ainda falta comprar, está em [`MATERIALS.md`](MATERIALS.md). Resumo do essencial:

| Quantidade | Componente | Especificação |
|:---:|---|---|
| 1x | ESP32 DevKit | ESP32-WROOM-32, Wi-Fi 2,4 GHz |
| 1x | Display OLED SSD1306 | 128×64, I2C (GPIO21 = SDA, GPIO22 = SCL), endereço `0x3C` |
| 1x | **Sensor DS18B20** 🛒 | Sonda à prova d'água ou TO-92, 1-Wire (GPIO13) + resistor 4,7 kΩ |
| 1x | **LED IR 940 nm** 🛒 | 5 mm (TSAL6200, IR333 ou similar), com resistor de 33 Ω |
| 1x | **Receptor TSOP38238** 🛒 | Receptor IR demodulado de 38 kHz (GPIO14) + 100 Ω e 4,7 µF |
| 1x | Transistor 2N2222 (ou BC337) | Chaveia os ~100 mA do LED IR (base com 1 kΩ, pull-down de 10 kΩ) |
| 3x | Push buttons | Limite +, limite − e MODO (GPIO25, 26 e 27) |
| — | Jumpers, protoboard, fonte USB 5 V ≥ 1 A | — |

🛒 = ainda não comprado.

---

## 🔌 Pinagem

```
ESP32 DevKit
├── GPIO21 ↔ SDA da OLED
├── GPIO22 → SCL da OLED
├── GPIO13 ↔ DQ do DS18B20        [pull-up 4,7 kΩ para 3V3]
├── GPIO4  → 1 kΩ → base do 2N2222 [10 kΩ base-GND]
│            5 V → 33 Ω → LED IR (ânodo) → cátodo → coletor; emissor no GND
├── GPIO14 ← OUT do TSOP38238      [VS: 3V3 → 100 Ω, 4,7 µF ao GND]
├── GPIO25 ← botão +    ┐
├── GPIO26 ← botão −    ├ INPUT_PULLUP, outro terminal no GND
├── GPIO27 ← botão MODO ┘
├── 3V3    → VCC da OLED, VDD do DS18B20, filtro do TSOP
├── 5V/VIN → resistor do LED IR (alimentação do emissor)
└── GND    → GND comum
```

Nenhum pino de strapping (0, 2, 12, 15) é usado, e nenhum ADC é necessário (o DS18B20 é digital).

---

## 🖼️ Esquemático

O arquivo `Esquemático/ir_thermostat_gree.asc` abre no **LTspice** e traz o circuito dividido em seis módulos (alimentação e botões, ESP32, OLED, emissor IR, receptor IR e DS18B20), ligados por rótulos de rede (`IRTX`, `IRRX`, `DQ`, `VSIR`, `SDA`, `SCL`, `V33`: mesmo nome = mesmo fio), com uma legenda "COMO MONTAR" na própria folha. ESP32, OLED, TSOP38238, DS18B20 e botões são símbolos próprios (`.asy`) com modelos simplificados em `modelos_simulacao.lib`; **mantenha todos esses arquivos na mesma pasta** `Esquemático/`.

A simulação (`.tran`) gera a portadora de 38 kHz no GPIO4 do modelo do ESP32: plote `I(D1)` para ver os **~100 mA de pico no LED IR**, definidos pelo resistor de 33 Ω (faixa recomendada de 22 a 47 Ω), e `V(irrx)` para conferir a saída do receptor em nível alto sem sinal.

Coloque as fotos e capturas do projeto em `circuit_images/`.

---

## 🎛️ Uso

| Onde | Ação | Efeito |
|---|---|---|
| Botão **+** / **−** | toque | Limite ±0,5 °C (de 16 a 30 °C, faixa do protocolo Gree) |
| Botão **MODO** | toque | Alterna entre **AUTO** (histerese) e **MANUAL** |
| Botão **MODO** | segurar 2 s | Liga/desliga o AC manualmente (respeita o tempo mínimo) |
| Dashboard | `http://termostato.local` | Temperatura, limite, estado suposto, último comando, modo, modelo do controle |

A OLED mostra a temperatura em destaque, `AUTO`/`MAN`, o limite com a histerese, o estado suposto do AC (com a contagem regressiva do tempo mínimo), o último comando com a origem (`auto`, `manual`, `controle`, `falha_sensor`) e o IP.

### API

| Método | Rota | Parâmetros | Resposta |
|---|---|---|---|
| `GET` | `/api/state` | — | Estado completo em JSON |
| `POST` | `/api/setpoint` | `valor=24.5` (aceita `24,5`) ou corpo `{"limite":24.5}` | Estado, ou `400` se fora de 16..30 °C |
| `POST` | `/api/auto` | `ativo=1\|0` | Estado |
| `POST` | `/api/power` | `ligado=1\|0` | Estado, ou `400` se o compressor ainda está protegido |
| `POST` | `/api/mode` | `modo=resfriar\|aquecer` | Estado |
| `POST` | `/api/model` | `modelo=YAW1F\|YBOFB\|YX1FSF` | Estado |

```json
{"temperatura":25.44,"sensorOk":true,"limite":24.5,"histerese":0.5,"modo":"resfriar",
 "automatico":true,"acLigado":true,"tempAlvoAC":25,
 "ultimoComando":{"acao":"LIGAR","origem":"auto","haSegundos":42},
 "bloqueioSegundos":138,"aguardandoIntervalo":false,"modeloGree":"YAW1F",
 "leiturasRejeitadas":3,"rssi":-61,"uptime":3600,"heapLivre":210000}
```

Limite, modo, automático e modelo ficam salvos na NVS (`Preferences`) e sobrevivem a um reinício.

---

## 💻 Como Funciona

### Fase 1: capturar o controle original

O protocolo Gree tem variantes (`YAW1F`, `YBOFB`, `YX1FSF`). Antes de tudo, grave `tools/ir_dump/ir_dump.ino` (baseado no exemplo `IRrecvDumpV2` da IRremoteESP8266), aponte o controle do AC para o TSOP38238 e veja no Monitor Serial o `Protocol: GREE` e o `Model:` da descrição. Esse modelo vai em `GREE_MODELO_PADRAO` (`config.h`) ou no seletor do dashboard.

### Fase 2: termostato

```
DS18B20 ──► FiltroSensor ──► Termostato.avaliar() ──► Acao ──► IRGreeAC.send()
 (2 s)      rejeita -127/85,    histerese ±0,5 °C        LIGAR: on + modo + temp alvo
            saltos, média de 5  tempo mínimo 3 min       DESLIGAR: off
TSOP38238 ──► IRrecv (GREE) ──► Termostato.sincronizarControle()  (estado suposto)
```

- **Sensor sem travar o loop:** `setWaitForConversion(false)`; o firmware pede a conversão e só lê 800 ms depois.
- **Filtro (`filtro_sensor.cpp`):** o DS18B20 devolve `-127 °C` quando está desconectado e `85 °C` quando lê o registrador de reset (antes da conversão ou após queda de alimentação). Os dois são descartados, junto com leituras fora de −55..125 °C e saltos maiores que 8 °C (um salto só é aceito se se repetir três vezes, como quando a sonda muda de lugar). A temperatura usada é a média das últimas 5 leituras boas, e sem leitura boa por 30 s o sensor é dado como inválido.
- **Controlador (`termostato.cpp`):** histerese, tempo mínimo entre comandos (com aritmética que sobrevive ao overflow do `millis()`), modo aquecer (sentido invertido) e **falha segura**: com o sensor inválido por 5 min, o AC é desligado.
- **Envio IR:** `IRGreeAC` com `setModel()` configurável; ao ligar, programa o modo (frio/calor), a temperatura alvo (limite arredondado, 16..30 °C) e a ventilação. O receptor fica desligado durante a transmissão e ignora o eco do próprio LED por 600 ms.
- **JSON (`api_json.cpp`):** montado com `snprintf`, sem biblioteca, e com `null` quando o sensor está inválido; os parâmetros da API são validados (vírgula decimal, lixo no fim, NaN/inf).

---

## 🧪 Testes e CI

Toda a lógica de decisão está fora do `.ino`, em C++ puro, com o tempo entrando como parâmetro. Assim ela roda no PC, sem placa, com o framework **Unity** vendorizado em `tests/vendor/`:

```bash
make -C tests            # Linux / macOS / CI
mingw32-make -C tests    # Windows (MSYS2 UCRT64)
```

| Arquivo | Testes | O que cobre |
|---|:---:|---|
| `tests/test_termostato.cpp` | 25 | Banda morta, liga/desliga nos limites exatos, sem oscilação com ruído de ±0,3 °C por 1 h, tempo mínimo (inclusive no overflow do `millis()`), comandos manuais bloqueados, modo aquecer, falha do sensor que desliga o AC após 5 min, controle original atualizando o estado suposto, validação e arredondamento do limite, temperatura alvo do AC |
| `tests/test_filtro_sensor.cpp` | 15 | `-127` e `85` rejeitados (e `85` aceito quando a temperatura já estava perto), NaN, fora da faixa, média móvel de 5, salto isolado rejeitado, salto repetido vira novo patamar, validade de 30 s |
| `tests/test_api_json.cpp` | 13 | JSON completo byte a byte, `null` para sensor inválido/NaN, buffer pequeno, escape, parâmetros numéricos/booleanos/modelo válidos e inválidos, corpo JSON |
| `tests/test_debounce.cpp` | 5 | Debounce dos botões |

O **GitHub Actions** (`.github/workflows/ci.yml`) roda a suíte e compila com `arduino-cli compile --profile ci` (core ESP32 3.1.1 e bibliotecas com versão fixa em `sketch.yaml`) **o firmware e a ferramenta `tools/ir_dump`** em todo push e pull request.

---

## 🗂️ Estrutura dos Arquivos

```
ir_thermostat_gree/
├── README.md                          # Esta documentação
├── MATERIALS.md                       # Lista de materiais (com o que falta comprar)
├── post_linkedin.txt                  # Rascunho de post
├── .gitignore                         # Ignora secrets.h e artefatos de teste
├── .github/
│   ├── workflows/ci.yml               # Testes + compilação do firmware e do ir_dump
│   └── PULL_REQUEST_TEMPLATE.md
├── Esquemático/
│   ├── ir_thermostat_gree.asc         # Esquema (LTspice)
│   ├── ESP32_TERMO.asy, OLED_I2C.asy  # Símbolos do ESP32 e da OLED
│   ├── TSOP38238.asy, DS18B20.asy     # Símbolos do receptor IR e do sensor
│   ├── BTN.asy                        # Símbolo do botão
│   └── modelos_simulacao.lib          # Modelos simplificados + LED IR 940 nm
├── sketch_ir_thermostat_gree/
│   ├── sketch_ir_thermostat_gree.ino  # Firmware (hardware, rede, IR e desenho)
│   ├── config.h                       # Pinos, histerese, tempos, modelo Gree
│   ├── termostato.h / .cpp            # Histerese, tempo mínimo, estado suposto (C++ puro)
│   ├── filtro_sensor.h / .cpp         # Filtro do DS18B20 (C++ puro)
│   ├── api_json.h / .cpp              # JSON e parâmetros da API (C++ puro)
│   ├── debounce.h / .cpp              # Debounce dos botões (C++ puro)
│   ├── sketch.yaml                    # Core e bibliotecas fixados (CI)
│   ├── secrets_example.h              # Modelo das credenciais (versionado)
│   └── secrets.h                      # Suas credenciais (NÃO versionado)
├── tools/ir_dump/
│   ├── ir_dump.ino                    # Captura do controle original (IRrecvDumpV2)
│   └── sketch.yaml
├── tests/                             # Unity + testes da lógica
└── circuit_images/                    # Fotos da montagem
```

---

## 🚀 Como Usar

1. Instale o core **esp32 3.x** no Arduino IDE e as bibliotecas `IRremoteESP8266` (2.9.0+, compatível com o core 3.x), `OneWire`, `DallasTemperature`, `Adafruit SSD1306` e `Adafruit GFX`.
2. Monte o circuito seguindo o esquemático.
3. Grave `tools/ir_dump` e descubra o modelo do seu controle Gree.
4. Copie `secrets_example.h` para `secrets.h` e preencha o Wi-Fi.
5. Ajuste `config.h` se precisar (modelo, histerese, tempo mínimo) e grave `sketch_ir_thermostat_gree`.
6. Abra `http://termostato.local` (ou o IP mostrado na OLED).

---

## ⚠️ Segurança e Limitações

- **Malha aberta:** se o sinal IR não chegar ao AC (obstáculo, LED desalinhado), o estado suposto fica errado. O receptor corrige quando o controle original é usado, mas não detecta comandos perdidos.
- **Tempo mínimo de 3 min** vale para tudo, inclusive para os botões e o dashboard; a OLED e o JSON mostram quanto falta.
- O dashboard **não tem autenticação**: use só na rede doméstica.
- A resposta do AC aos comandos depende do modelo; confira com o `ir_dump` antes.
- **Ainda não testado em hardware real** (peças não compradas).

---

## 👤 Autor

| [<img src="https://github.com/Grolla05.png" width="80"><br>**Felipe Grolla Freitas**](https://github.com/Grolla05) |
| :---: |

<div align="center">

Evolução do [Thermostat](https://github.com/Grolla05/Thermostat) · [Licença MIT](https://choosealicense.com/licenses/mit/)

</div>
