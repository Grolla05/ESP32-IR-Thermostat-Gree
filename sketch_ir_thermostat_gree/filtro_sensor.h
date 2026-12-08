#pragma once
// Filtro das leituras do DS18B20 em C++ puro (sem Arduino.h): testável no host.
//
// Erros conhecidos do DS18B20 / DallasTemperature:
//   -127 °C (DEVICE_DISCONNECTED_C): sensor desconectado ou CRC ruim.
//    85 °C: valor de reset do scratchpad (leu antes de terminar a conversão,
//           ou o sensor reiniciou por queda de alimentação).
// O filtro rejeita esses códigos, valores fora da faixa do sensor e saltos
// absurdos entre leituras, e entrega a média móvel das últimas leituras boas.
#include <stdint.h>

struct ConfigFiltro {
  float    minimo        = -55.0f;   // faixa do DS18B20
  float    maximo        = 125.0f;
  float    saltoMax      = 8.0f;     // °C entre leituras consecutivas aceitas
  uint8_t  saltosParaAceitar = 3;    // N leituras coerentes fora do salto = novo patamar
  uint32_t validadeMs    = 30000UL;  // sem leitura boa por 30 s -> inválido
};

enum class Rejeicao : uint8_t { NENHUMA, DESCONECTADO, RESET_85, FORA_FAIXA, SALTO, NAO_NUMERO };

class FiltroSensor {
 public:
  static const uint8_t kJanela = 5;  // média móvel

  explicit FiltroSensor(const ConfigFiltro& cfg = ConfigFiltro());

  // Entrega a leitura crua (°C). Retorna o motivo da rejeição (NENHUMA = aceita).
  Rejeicao amostra(float bruto, uint32_t agora);

  // Há leitura boa recente?
  bool  valido(uint32_t agora) const;
  // Média das últimas leituras aceitas (só faz sentido se valido()).
  float valor() const;

  uint32_t aceitas() const { return aceitas_; }
  uint32_t rejeitadas() const { return rejeitadas_; }
  Rejeicao ultimaRejeicao() const { return ultimaRejeicao_; }
  void reset();

 private:
  void empurrar(float v, uint32_t agora);

  ConfigFiltro cfg_;
  float    janela_[kJanela];
  uint8_t  n_ = 0;
  uint8_t  pos_ = 0;
  float    ultimaBoa_ = 0.0f;
  bool     temBoa_ = false;
  uint32_t ultimaBoaEm_ = 0;
  // candidato a novo patamar (salto grande que se repete)
  float    candidato_ = 0.0f;
  uint8_t  repeticoes_ = 0;
  uint32_t aceitas_ = 0;
  uint32_t rejeitadas_ = 0;
  Rejeicao ultimaRejeicao_ = Rejeicao::NENHUMA;
};

const char* nomeRejeicao(Rejeicao r);
