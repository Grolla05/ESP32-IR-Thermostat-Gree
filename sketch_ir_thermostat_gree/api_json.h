#pragma once
// JSON do dashboard e parsing dos parâmetros da API, em C++ puro (sem Arduino.h).
// Sem biblioteca de JSON: o estado é pequeno e fixo, então snprintf resolve e
// fica fácil de testar no host.
#include <stddef.h>
#include <stdint.h>

struct EstadoApi {
  bool        sensorOk;
  float       temperatura;     // °C (ignorado se !sensorOk -> null)
  float       limite;
  float       histerese;
  const char* modo;            // "resfriar" | "aquecer"
  bool        automatico;
  bool        acLigado;        // estado SUPOSTO (malha aberta)
  uint8_t     tempAlvoAC;      // temperatura programada no AC ao ligar
  const char* ultimoComando;   // "LIGAR" | "DESLIGAR" | "NENHUMA"
  const char* origemComando;   // "auto" | "manual" | "controle" | "falha_sensor" | "nenhuma"
  int32_t     ultimoComandoHaS;  // segundos desde o último comando (-1 = nunca)
  uint32_t    bloqueioS;       // segundos até liberar o próximo comando
  bool        aguardando;      // histerese pede mudança, segurada pelo tempo mínimo
  const char* modeloGree;      // "YAW1F" | "YBOFB" | "YX1FSF"
  uint32_t    leiturasRejeitadas;
  int32_t     rssi;
  uint32_t    uptimeS;
  uint32_t    heapLivre;
};

// Escreve o JSON em buf. Retorna o tamanho escrito (sem o '\0') ou 0 se não coube.
size_t montarJsonEstado(char* buf, size_t tam, const EstadoApi& e);

// Lê um número decimal de um parâmetro de formulário/query ("24.5" ou "24,5").
// Rejeita vazio, lixo no fim, NaN/inf. Espaços nas pontas são tolerados.
bool lerNumero(const char* txt, float* out);

// Procura "chave": <número> num corpo JSON simples, ex. {"limite": 24.5}.
bool extrairNumeroJson(const char* json, const char* chave, float* out);

// Booleano de formulário: 1/0, true/false, on/off, sim/nao (sem diferenciar maiúsculas).
bool lerBool(const char* txt, bool* out);

// Modelo do controle Gree (valores iguais ao enum gree_ac_remote_model_t da
// IRremoteESP8266: YAW1F = 1, YBOFB = 2, YX1FSF = 3). Aceita nome ou número.
// Retorna 0 se inválido.
uint8_t lerModeloGree(const char* txt);
const char* nomeModeloGree(uint8_t modelo);

// Escapa texto para dentro de uma string JSON (aspas, barra, controles).
// Retorna false se não coube.
bool escaparJson(const char* in, char* out, size_t tam);
