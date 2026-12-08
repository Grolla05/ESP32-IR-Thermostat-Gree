#include "api_json.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {
bool igualSemCaixa(const char* a, const char* b) {
  while (*a && *b) {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    a++;
    b++;
  }
  return *a == *b;
}

const char* ouVazio(const char* s) { return s ? s : ""; }
}  // namespace

bool escaparJson(const char* in, char* out, size_t tam) {
  if (!out || tam == 0) return false;
  size_t j = 0;
  for (const char* p = ouVazio(in); *p; p++) {
    const unsigned char c = (unsigned char)*p;
    char tmp[8];
    const char* rep = nullptr;
    if (c == '"') rep = "\\\"";
    else if (c == '\\') rep = "\\\\";
    else if (c == '\n') rep = "\\n";
    else if (c == '\r') rep = "\\r";
    else if (c == '\t') rep = "\\t";
    else if (c < 0x20) {
      snprintf(tmp, sizeof(tmp), "\\u%04x", c);
      rep = tmp;
    }
    if (rep) {
      size_t n = strlen(rep);
      if (j + n >= tam) { out[0] = '\0'; return false; }
      memcpy(out + j, rep, n);
      j += n;
    } else {
      if (j + 1 >= tam) { out[0] = '\0'; return false; }
      out[j++] = (char)c;
    }
  }
  out[j] = '\0';
  return true;
}

size_t montarJsonEstado(char* buf, size_t tam, const EstadoApi& e) {
  if (!buf || tam == 0) return 0;
  char temp[16];
  if (e.sensorOk && isfinite(e.temperatura)) snprintf(temp, sizeof(temp), "%.2f", (double)e.temperatura);
  else snprintf(temp, sizeof(temp), "null");

  char modo[16], ult[16], origem[16], modelo[16];
  if (!escaparJson(e.modo, modo, sizeof(modo)) || !escaparJson(e.ultimoComando, ult, sizeof(ult)) ||
      !escaparJson(e.origemComando, origem, sizeof(origem)) ||
      !escaparJson(e.modeloGree, modelo, sizeof(modelo))) {
    buf[0] = '\0';
    return 0;
  }

  const int n = snprintf(
      buf, tam,
      "{\"temperatura\":%s,\"sensorOk\":%s,\"limite\":%.1f,\"histerese\":%.1f,"
      "\"modo\":\"%s\",\"automatico\":%s,\"acLigado\":%s,\"tempAlvoAC\":%u,"
      "\"ultimoComando\":{\"acao\":\"%s\",\"origem\":\"%s\",\"haSegundos\":%ld},"
      "\"bloqueioSegundos\":%lu,\"aguardandoIntervalo\":%s,\"modeloGree\":\"%s\","
      "\"leiturasRejeitadas\":%lu,\"rssi\":%ld,\"uptime\":%lu,\"heapLivre\":%lu}",
      temp, e.sensorOk ? "true" : "false", (double)e.limite, (double)e.histerese, modo,
      e.automatico ? "true" : "false", e.acLigado ? "true" : "false", (unsigned)e.tempAlvoAC, ult,
      origem, (long)e.ultimoComandoHaS, (unsigned long)e.bloqueioS, e.aguardando ? "true" : "false",
      modelo, (unsigned long)e.leiturasRejeitadas, (long)e.rssi, (unsigned long)e.uptimeS,
      (unsigned long)e.heapLivre);
  if (n < 0 || (size_t)n >= tam) {
    buf[0] = '\0';
    return 0;
  }
  return (size_t)n;
}

bool lerNumero(const char* txt, float* out) {
  if (!txt || !out) return false;
  char tmp[24];
  size_t len = strlen(txt);
  if (len == 0 || len >= sizeof(tmp)) return false;
  for (size_t i = 0; i <= len; i++) tmp[i] = (txt[i] == ',') ? '.' : txt[i];

  const char* p = tmp;
  while (isspace((unsigned char)*p)) p++;
  if (*p == '\0') return false;
  char* fim = nullptr;
  const float v = strtof(p, &fim);
  if (fim == p) return false;
  while (isspace((unsigned char)*fim)) fim++;
  if (*fim != '\0') return false;
  if (!isfinite(v)) return false;
  *out = v;
  return true;
}

bool extrairNumeroJson(const char* json, const char* chave, float* out) {
  if (!json || !chave || !out) return false;
  char padrao[40];
  if (snprintf(padrao, sizeof(padrao), "\"%s\"", chave) >= (int)sizeof(padrao)) return false;
  const char* p = strstr(json, padrao);
  if (!p) return false;
  p += strlen(padrao);
  while (isspace((unsigned char)*p)) p++;
  if (*p != ':') return false;
  p++;
  while (isspace((unsigned char)*p)) p++;
  // aceita número entre aspas também: "limite": "24.5"
  bool aspas = false;
  if (*p == '"') { aspas = true; p++; }
  char* fim = nullptr;
  const float v = strtof(p, &fim);
  if (fim == p || !isfinite(v)) return false;
  if (aspas && *fim != '"') return false;
  if (!aspas && !(*fim == '\0' || *fim == ',' || *fim == '}' || isspace((unsigned char)*fim)))
    return false;
  *out = v;
  return true;
}

bool lerBool(const char* txt, bool* out) {
  if (!txt || !out) return false;
  static const char* const sim[] = {"1", "true", "on", "sim", "ligar"};
  static const char* const nao[] = {"0", "false", "off", "nao", "desligar"};
  for (const char* s : sim)
    if (igualSemCaixa(txt, s)) { *out = true; return true; }
  for (const char* s : nao)
    if (igualSemCaixa(txt, s)) { *out = false; return true; }
  return false;
}

uint8_t lerModeloGree(const char* txt) {
  if (!txt) return 0;
  if (igualSemCaixa(txt, "YAW1F") || strcmp(txt, "1") == 0) return 1;
  if (igualSemCaixa(txt, "YBOFB") || strcmp(txt, "2") == 0) return 2;
  if (igualSemCaixa(txt, "YX1FSF") || strcmp(txt, "3") == 0) return 3;
  return 0;
}

const char* nomeModeloGree(uint8_t modelo) {
  switch (modelo) {
    case 1: return "YAW1F";
    case 2: return "YBOFB";
    case 3: return "YX1FSF";
    default: return "?";
  }
}
