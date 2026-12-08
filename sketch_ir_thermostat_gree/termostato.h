#pragma once
// Controlador do termostato em C++ puro (sem Arduino.h): testável no host.
//
// - Histerese: liga acima de limite + histerese, desliga abaixo de limite - histerese
//   (modo RESFRIAR; o modo AQUECER inverte o sentido).
// - Tempo mínimo entre comandos: protege o compressor de liga/desliga em sequência.
//   Vale também para comandos manuais (botão/dashboard).
// - Malha aberta: o ar-condicionado não responde ao ESP32, então "acLigado" é o
//   estado SUPOSTO (último comando enviado ou captado do controle original).
// - Falha do sensor: sem leitura válida por muito tempo, desliga o AC por segurança.
//
// O tempo entra sempre como parâmetro (millis() no firmware), com comparação
// por subtração para sobreviver ao overflow de 49,7 dias do millis().
#include <stdint.h>

enum class Acao : uint8_t { NENHUMA, LIGAR, DESLIGAR };
enum class ModoClima : uint8_t { RESFRIAR, AQUECER };
enum class Origem : uint8_t { NENHUMA, AUTO, MANUAL, CONTROLE, FALHA_SENSOR };

struct ConfigTermostato {
  float    histerese       = 0.5f;      // °C para cada lado do limite
  float    limiteMin       = 16.0f;     // faixa aceita pelo protocolo Gree
  float    limiteMax       = 30.0f;
  float    passo           = 0.5f;      // botões +/- e arredondamento
  uint32_t intervaloMinMs  = 180000UL;  // 3 min entre comandos (compressor)
  uint32_t falhaSensorMs   = 300000UL;  // 5 min sem leitura válida -> desliga
};

class Termostato {
 public:
  explicit Termostato(const ConfigTermostato& cfg = ConfigTermostato(),
                      float limiteInicial = 24.0f);

  // Chamado a cada ciclo. sensorOk=false quando o filtro não tem leitura válida.
  // Retorna a ação que o firmware deve transmitir por IR (já registrada como enviada).
  Acao avaliar(bool sensorOk, float temperatura, uint32_t agora);

  // Pedido manual (botão/dashboard). Respeita o tempo mínimo entre comandos.
  // Retorna a ação a transmitir (NENHUMA se já estava no estado ou se bloqueado).
  Acao pedirManual(bool ligar, uint32_t agora);

  // O receptor IR captou o controle original: atualiza o estado suposto e conta
  // como comando (o compressor acabou de mudar), sem transmitir nada.
  void sincronizarControle(bool ligado, uint32_t agora);

  // Limite: valida (finito, dentro da faixa) e arredonda para o passo.
  bool  definirLimite(float valor);
  // Botões: soma/subtrai passos, saturando na faixa.
  void  ajustarLimite(int passos);
  float limite() const { return limite_; }

  void setAutomatico(bool on) { automatico_ = on; }
  bool automatico() const { return automatico_; }
  void setModo(ModoClima m) { modo_ = m; }
  ModoClima modo() const { return modo_; }

  bool   acLigado() const { return acLigado_; }
  Acao   ultimaAcao() const { return ultimaAcao_; }
  Origem ultimaOrigem() const { return ultimaOrigem_; }
  bool   houveComando() const { return houveComando_; }
  uint32_t ultimoComandoEm() const { return ultimoComandoEm_; }

  // Quanto falta (ms) para o próximo comando ser permitido; 0 = liberado.
  uint32_t bloqueioRestante(uint32_t agora) const;
  // true se a histerese pede uma mudança, mas o tempo mínimo está segurando.
  bool aguardandoIntervalo() const { return aguardando_; }

  // Temperatura a programar no AC ao ligar: limite arredondado, saturado em 16..30.
  uint8_t tempAlvoAC() const;

  const ConfigTermostato& config() const { return cfg_; }

 private:
  Acao executar(bool ligar, Origem origem, uint32_t agora);
  bool podeComandar(uint32_t agora) const;

  ConfigTermostato cfg_;
  float     limite_;
  bool      automatico_      = true;
  ModoClima modo_            = ModoClima::RESFRIAR;
  bool      acLigado_        = false;
  bool      houveComando_    = false;
  uint32_t  ultimoComandoEm_ = 0;
  Acao      ultimaAcao_      = Acao::NENHUMA;
  Origem    ultimaOrigem_    = Origem::NENHUMA;
  bool      aguardando_      = false;
  bool      sensorJaFalhou_  = false;
  uint32_t  falhaDesde_      = 0;
};

const char* nomeAcao(Acao a);
const char* nomeOrigem(Origem o);
const char* nomeModo(ModoClima m);
