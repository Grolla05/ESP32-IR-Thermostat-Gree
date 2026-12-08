#include "filtro_sensor.h"

#include <math.h>

FiltroSensor::FiltroSensor(const ConfigFiltro& cfg) : cfg_(cfg) { reset(); }

void FiltroSensor::reset() {
  for (uint8_t i = 0; i < kJanela; i++) janela_[i] = 0.0f;
  n_ = pos_ = 0;
  temBoa_ = false;
  ultimaBoa_ = 0.0f;
  ultimaBoaEm_ = 0;
  repeticoes_ = 0;
  aceitas_ = rejeitadas_ = 0;
  ultimaRejeicao_ = Rejeicao::NENHUMA;
}

void FiltroSensor::empurrar(float v, uint32_t agora) {
  janela_[pos_] = v;
  pos_ = (uint8_t)((pos_ + 1) % kJanela);
  if (n_ < kJanela) n_++;
  ultimaBoa_ = v;
  temBoa_ = true;
  ultimaBoaEm_ = agora;
  repeticoes_ = 0;
  aceitas_++;
  ultimaRejeicao_ = Rejeicao::NENHUMA;
}

Rejeicao FiltroSensor::amostra(float bruto, uint32_t agora) {
  Rejeicao r = Rejeicao::NENHUMA;
  if (!isfinite(bruto)) {
    r = Rejeicao::NAO_NUMERO;
  } else if (bruto <= -126.0f) {  // DEVICE_DISCONNECTED_C = -127
    r = Rejeicao::DESCONECTADO;
  } else if (bruto == 85.0f && (!temBoa_ || fabsf(ultimaBoa_ - 85.0f) > cfg_.saltoMax)) {
    // 85,0 exato só é aceito se a temperatura já estava perto disso.
    r = Rejeicao::RESET_85;
  } else if (bruto < cfg_.minimo || bruto > cfg_.maximo) {
    r = Rejeicao::FORA_FAIXA;
  } else if (temBoa_ && fabsf(bruto - ultimaBoa_) > cfg_.saltoMax) {
    // Salto grande: pode ser ruído ou mudança real (sensor trocado de lugar).
    // Aceita só se o novo valor se repetir de forma coerente.
    if (repeticoes_ > 0 && fabsf(bruto - candidato_) <= cfg_.saltoMax / 2.0f) {
      repeticoes_++;
    } else {
      repeticoes_ = 1;
    }
    candidato_ = bruto;
    if (repeticoes_ >= cfg_.saltosParaAceitar) {
      n_ = pos_ = 0;  // novo patamar: descarta a média antiga
      empurrar(bruto, agora);
      return Rejeicao::NENHUMA;
    }
    r = Rejeicao::SALTO;
  }

  if (r != Rejeicao::NENHUMA) {
    rejeitadas_++;
    ultimaRejeicao_ = r;
    if (r != Rejeicao::SALTO) repeticoes_ = 0;
    return r;
  }
  empurrar(bruto, agora);
  return Rejeicao::NENHUMA;
}

bool FiltroSensor::valido(uint32_t agora) const {
  return temBoa_ && (uint32_t)(agora - ultimaBoaEm_) <= cfg_.validadeMs;
}

float FiltroSensor::valor() const {
  if (n_ == 0) return NAN;
  float soma = 0.0f;
  for (uint8_t i = 0; i < n_; i++) soma += janela_[i];
  return soma / n_;
}

const char* nomeRejeicao(Rejeicao r) {
  switch (r) {
    case Rejeicao::DESCONECTADO: return "desconectado (-127)";
    case Rejeicao::RESET_85:     return "reset (85)";
    case Rejeicao::FORA_FAIXA:   return "fora da faixa";
    case Rejeicao::SALTO:        return "salto";
    case Rejeicao::NAO_NUMERO:   return "NaN";
    default:                     return "ok";
  }
}
