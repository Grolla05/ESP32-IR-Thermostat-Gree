# 🧰 Lista de Materiais — IR Thermostat Gree

Tudo o que é preciso para montar o termostato (ESP32 + DS18B20 + emissor/receptor IR + OLED) que comanda o ar-condicionado Gree.

**Legenda:** ✅ essencial · ➕ opcional · 🛒 **falta comprar** · 📦 já no estoque (segundo o roadmap de ESP32 do vault)

---

## 🛒 Comprar antes de montar

Estas três peças **ainda não foram compradas** e bloqueiam o teste em hardware:

| Qtd | Componente | Especificação | Função no projeto |
|:---:|---|---|---|
| 1x (sugiro 2) | **Receptor IR TSOP38238** | Demodulado 38 kHz, 2,5–5,5 V (VS1838B serve como alternativa barata) | Captura o controle original (`tools/ir_dump`) e sincroniza o estado suposto |
| 2x | **LED IR 940 nm** | 5 mm, ≥ 100 mA pulsado (TSAL6200, IR333-A ou similar) | Transmite os comandos para o AC (o segundo é reserva/ângulo extra) |
| 1x | **Sensor DS18B20** | Sonda à prova d'água com cabo de 1 m (ou TO-92) | Temperatura do ambiente (1-Wire, ±0,5 °C) |

---

## 1. Eletrônica

### ✅ Essenciais

| Qtd | Componente | Especificação | Função no projeto | Estoque |
|:---:|---|---|---|:---:|
| 1x | Placa ESP32 DevKit | ESP32-WROOM-32 (30 ou 38 pinos), Wi-Fi 2,4 GHz | Controle, IR, dashboard web | 📦 |
| 1x | Display OLED | SSD1306 0,96" 128×64, **I2C**, endereço `0x3C` | Temperatura, limite, último comando | 📦 |
| 1x | Receptor TSOP38238 | ver acima | GPIO14 | 🛒 |
| 1x | LED IR 940 nm | ver acima | Emissor (via transistor) | 🛒 |
| 1x | Sensor DS18B20 | ver acima | GPIO13 | 🛒 |
| 1x | Transistor NPN | 2N2222 ou BC337 | Chaveia ~100 mA do LED IR | 📦 |
| 1x | Resistor 33 Ω | 1/4 W (faixa 22–47 Ω) | Limita a corrente do LED IR | 📦 |
| 1x | Resistor 1 kΩ | 1/4 W | Base do transistor | 📦 |
| 1x | Resistor 10 kΩ | 1/4 W | Pull-down da base (LED apagado no boot) | 📦 |
| 1x | Resistor 4,7 kΩ | 1/4 W | Pull-up do 1-Wire (DQ) | 📦 |
| 1x | Resistor 100 Ω | 1/4 W | Filtro de alimentação do TSOP | 📦 |
| 1x | Capacitor 4,7 µF | eletrolítico ou cerâmico, ≥ 10 V | Filtro de alimentação do TSOP | 📦 |
| 3x | Botão tátil | 6×6 mm, normalmente aberto | Limite +, limite −, MODO | 📦 |
| 1x | Fonte USB 5 V | ≥ 1 A | Alimenta ESP32 e o LED IR | — |
| 1x | Cabo USB de dados | Conector da sua placa | Gravar o firmware | — |
| 1x | Protoboard | 400 ou 830 pontos | Montagem | 📦 |
| 15+ | Jumpers Dupont | Macho-macho e macho-fêmea | Ligações | 📦 |

### ➕ Opcionais

| Qtd | Componente | Especificação | Função |
|:---:|---|---|---|
| 1x | Capacitor eletrolítico | 100–470 µF / 10 V | Segura a alimentação nos picos do Wi-Fi e do LED IR |
| 1x | Segundo LED IR em série | mesmo modelo (ajuste o resistor para ~15 Ω) | Mais alcance / dois ângulos |
| 1x | Caixa impressa em 3D | com janela para o LED e o receptor | Instalação na parede, com visada para o AC |

---

## 2. Bibliotecas (versões fixadas no `sketch.yaml`)

| Biblioteca | Versão | Uso |
|---|---|---|
| IRremoteESP8266 | 2.9.0 | `IRGreeAC`, `IRrecv` (primeira versão compatível com o core ESP32 3.x) |
| OneWire | 2.3.8 | Barramento do DS18B20 |
| DallasTemperature | 4.0.6 | Leitura do DS18B20 |
| Adafruit SSD1306 | 2.5.13 | OLED |
| Adafruit GFX Library | 1.11.11 | Desenho na OLED |
| Adafruit BusIO | 1.16.2 | Dependência da Adafruit |
| Core esp32 | 3.1.1 | `WebServer`, `Preferences`, `ESPmDNS` |

---

## 3. Ferramentas

- Arduino IDE 2.x (ou arduino-cli) com o core esp32 3.x
- LTspice (abrir/simular o esquemático)
- Câmera do celular: aponte para o LED IR durante o envio, a maioria das câmeras mostra o brilho infravermelho (bom teste rápido)
- Multímetro (conferir 3V3/5V e a continuidade do DQ)
