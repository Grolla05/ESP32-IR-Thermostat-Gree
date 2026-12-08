/*
 * ir_dump — captura o controle original do ar-condicionado Gree.
 * Ferramenta auxiliar do Termostato IR (fase 1 do projeto).
 *
 * Baseado no exemplo IRrecvDumpV2 da biblioteca IRremoteESP8266
 * (Ken Shirriff, David Conran e colaboradores — LGPL-2.1), simplificado
 * e comentado em português.
 *
 * Ligação: OUT do TSOP38238 no GPIO14, VS no 3V3, GND no GND
 *          (filtro do datasheet: 100 Ω em série no VS + 4,7 µF para GND).
 *
 * Como usar:
 *   1. Grave este sketch, abra o Monitor Serial em 115200.
 *   2. Aponte o controle do Gree para o receptor e aperte LIGAR, DESLIGAR,
 *      mude a temperatura e o modo.
 *   3. Anote o "Protocol" (deve ser GREE) e o "Model" da descrição
 *      (YAW1F, YBOFB ou YX1FSF). Use esse modelo em GREE_MODELO_PADRAO no
 *      config.h do termostato, ou troque pelo dashboard (POST /api/model).
 *   4. Se aparecer UNKNOWN, guarde o rawData impresso: ele pode ser
 *      retransmitido com IRsend::sendRaw para testes.
 */
#include <Arduino.h>
#include <IRremoteESP8266.h>
#include <IRrecv.h>
#include <IRac.h>
#include <IRtext.h>
#include <IRutils.h>

const uint16_t kRecvPin = 14;
const uint32_t kBaudRate = 115200;
// Buffer grande e timeout longo: quadros de ar-condicionado são compridos.
const uint16_t kCaptureBufferSize = 1024;
const uint8_t kTimeout = 50;
const uint16_t kMinUnknownSize = 12;  // ignora ruído curto
const uint8_t kTolerancePercentage = kTolerance;

IRrecv irrecv(kRecvPin, kCaptureBufferSize, kTimeout, true);
decode_results results;
uint32_t capturas = 0;

void setup() {
  Serial.begin(kBaudRate);
  while (!Serial) delay(50);
  Serial.printf("\nir_dump: aguardando sinais no GPIO%u (IRremoteESP8266 v%s)\n", kRecvPin,
                _IRREMOTEESP8266_VERSION_STR);
#if DECODE_HASH
  irrecv.setUnknownThreshold(kMinUnknownSize);
#endif
  irrecv.setTolerance(kTolerancePercentage);
  irrecv.enableIRIn();
}

void loop() {
  if (!irrecv.decode(&results)) return;
  capturas++;
  uint32_t agora = millis();
  Serial.printf("==== captura %lu em %lu.%03lu s ====\n", (unsigned long)capturas,
                (unsigned long)(agora / 1000), (unsigned long)(agora % 1000));
  if (results.overflow)
    Serial.printf("AVISO: buffer cheio (%u). Aumente kCaptureBufferSize.\n", kCaptureBufferSize);

  // Protocolo, tamanho e valor
  Serial.print(resultToHumanReadableBasic(&results));

  // Descrição do estado do ar-condicionado (inclui "Model:" no Gree)
  String descricao = IRAcUtils::resultAcToString(&results);
  if (descricao.length()) Serial.println("Descricao: " + descricao);
  if (results.decode_type == decode_type_t::GREE)
    Serial.println(">>> Protocolo GREE reconhecido: anote o Model acima.");
  yield();

  // Código-fonte pronto para colar (rawData / state[])
  Serial.println(resultToSourceCode(&results));
  Serial.println();
  yield();
  irrecv.resume();
}
