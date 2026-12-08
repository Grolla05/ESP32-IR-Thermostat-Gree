#include "termostato.h"

#include <math.h>

namespace {
float saturar(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
float arredondarPasso(float v, float passo) {
  if (passo <= 0.0f) return v;
  return roundf(v / passo) * passo;
}
}  // namespace

Termostato::Termostato(const ConfigTermostato& cfg, float limiteInicial) : cfg_(cfg) {
  limite_ = saturar(arredondarPasso(limiteInicial, cfg_.passo), cfg_.limiteMin, cfg_.limiteMax);
  if (!isfinite(limite_)) limite_ = cfg_.limiteMin;
}

bool Termostato::podeComandar(uint32_t agora) const {
  if (!houveComando_) return true;  // primeiro comando sai na hora
  return (uint32_t)(agora - ultimoComandoEm_) >= cfg_.intervaloMinMs;
}

uint32_t Termostato::bloqueioRestante(uint32_t agora) const {
  if (podeComandar(agora)) return 0;
  return cfg_.intervaloMinMs - (uint32_t)(agora - ultimoComandoEm_);
}

Acao Termostato::executar(bool ligar, Origem origem, uint32_t agora) {
  if (ligar == acLigado_) return Acao::NENHUMA;
  if (!podeComandar(agora)) {
    aguardando_ = true;
    return Acao::NENHUMA;
  }
  aguardando_      = false;
  acLigado_        = ligar;
  houveComando_    = true;
  ultimoComandoEm_ = agora;
  ultimaAcao_      = ligar ? Acao::LIGAR : Acao::DESLIGAR;
  ultimaOrigem_    = origem;
  return ultimaAcao_;
}

Acao Termostato::avaliar(bool sensorOk, float temperatura, uint32_t agora) {
  if (!sensorOk || !isfinite(temperatura)) {
    if (!sensorJaFalhou_) {
      sensorJaFalhou_ = true;
      falhaDesde_     = agora;
    }
    aguardando_ = false;
    // Segurança: sem saber a temperatura, não deixa o AC ligado indefinidamente.
    if (acLigado_ && (uint32_t)(agora - falhaDesde_) >= cfg_.falhaSensorMs) {
      return executar(false, Origem::FALHA_SENSOR, agora);
    }
    return Acao::NENHUMA;
  }
  sensorJaFalhou_ = false;

  if (!automatico_) {
    aguardando_ = false;
    return Acao::NENHUMA;
  }

  const float alto  = limite_ + cfg_.histerese;
  const float baixo = limite_ - cfg_.histerese;
  bool querLigado   = acLigado_;  // dentro da banda morta: mantém
  if (modo_ == ModoClima::RESFRIAR) {
    if (temperatura > alto) querLigado = true;
    else if (temperatura < baixo) querLigado = false;
  } else {
    if (temperatura < baixo) querLigado = true;
    else if (temperatura > alto) querLigado = false;
  }

  if (querLigado == acLigado_) {
    aguardando_ = false;
    return Acao::NENHUMA;
  }
  return executar(querLigado, Origem::AUTO, agora);
}

Acao Termostato::pedirManual(bool ligar, uint32_t agora) {
  return executar(ligar, Origem::MANUAL, agora);
}

void Termostato::sincronizarControle(bool ligado, uint32_t agora) {
  // Mesmo que o estado não mude (ex.: só trocou a temperatura no controle),
  // o AC recebeu um comando: reinicia a contagem de proteção só se mudou.
  if (ligado != acLigado_) {
    houveComando_    = true;
    ultimoComandoEm_ = agora;
    ultimaAcao_      = ligado ? Acao::LIGAR : Acao::DESLIGAR;
  }
  acLigado_     = ligado;
  ultimaOrigem_ = Origem::CONTROLE;
  aguardando_   = false;
}

bool Termostato::definirLimite(float valor) {
  if (!isfinite(valor)) return false;
  const float r = arredondarPasso(valor, cfg_.passo);
  if (r < cfg_.limiteMin || r > cfg_.limiteMax) return false;
  limite_ = r;
  return true;
}

void Termostato::ajustarLimite(int passos) {
  limite_ = saturar(arredondarPasso(limite_ + passos * cfg_.passo, cfg_.passo),
                    cfg_.limiteMin, cfg_.limiteMax);
}

uint8_t Termostato::tempAlvoAC() const {
  float t = saturar(roundf(limite_), 16.0f, 30.0f);
  return (uint8_t)t;
}

const char* nomeAcao(Acao a) {
  switch (a) {
    case Acao::LIGAR:    return "LIGAR";
    case Acao::DESLIGAR: return "DESLIGAR";
    default:             return "NENHUMA";
  }
}

const char* nomeOrigem(Origem o) {
  switch (o) {
    case Origem::AUTO:         return "auto";
    case Origem::MANUAL:       return "manual";
    case Origem::CONTROLE:     return "controle";
    case Origem::FALHA_SENSOR: return "falha_sensor";
    default:                   return "nenhuma";
  }
}

const char* nomeModo(ModoClima m) { return m == ModoClima::AQUECER ? "aquecer" : "resfriar"; }
