/*
 * Termostato Inteligente com Controle IR do Ar-Condicionado Gree — ESP32
 * Autor: Felipe Grolla
 * Evolução do projeto Thermostat (Arduino): https://github.com/Grolla05/Thermostat
 *
 *   GPIO4  -> 1 kΩ -> base do 2N2222 (LED IR 940 nm + 33 Ω no coletor, 5 V)
 *   GPIO14 <- OUT do TSOP38238 (VS no 3V3 com filtro 100 Ω + 4,7 µF)
 *   GPIO13 <-> DQ do DS18B20 (pull-up 4,7 kΩ para 3V3)
 *   GPIO25 / GPIO26 / GPIO27 <- botões + / - / MODO (outro lado no GND)
 *   GPIO21 / GPIO22 -> SDA / SCL da OLED SSD1306 (0x3C)
 *
 * Regra do projeto: a lógica (histerese, tempo mínimo, estado suposto do AC,
 * filtro do sensor, JSON) fica em termostato/filtro_sensor/api_json (.h/.cpp,
 * C++ puro, testados em tests/). Este .ino só cuida de hardware, rede e desenho.
 * Credenciais: copie secrets_example.h para secrets.h e preencha.
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <IRrecv.h>
#include <IRutils.h>
#include <ir_Gree.h>

#include "secrets.h"
#include "config.h"
#include "debounce.h"
#include "termostato.h"
#include "filtro_sensor.h"
#include "api_json.h"

// ---------------- Objetos ----------------
Adafruit_SSD1306 display(OLED_LARGURA, OLED_ALTURA, &Wire, -1);
OneWire oneWire(PIN_ONEWIRE);
DallasTemperature sensores(&oneWire);
IRGreeAC ac(PIN_IR_TX);
IRGreeAC decodificador(PIN_IR_TX);  // só para interpretar quadros recebidos (nunca transmite)
IRrecv irrecv(PIN_IR_RX, 1024, 50, true);
decode_results resultadoIR;
WebServer server(80);
Preferences prefs;

ConfigTermostato cfgTermostato() {
  ConfigTermostato c;
  c.histerese = HISTERESE_C;
  c.intervaloMinMs = INTERVALO_MIN_MS;
  c.falhaSensorMs = FALHA_SENSOR_MS;
  return c;
}

Termostato termostato(cfgTermostato(), LIMITE_PADRAO_C);
FiltroSensor filtro;
Debounce btnMais(40, true), btnMenos(40, true), btnModo(40, true);

// ---------------- Estado do firmware ----------------
uint8_t  modeloGree          = GREE_MODELO_PADRAO;
bool     oledOk              = false;
bool     mdnsOk              = false;
bool     servidorIniciado    = false;
bool     conversaoPendente   = false;
uint32_t conversaoEm         = 0;
uint32_t ultimaLeitura       = 0;
uint32_t ultimaTentativaWiFi = 0;
uint32_t ultimoFrame         = 0;
uint32_t ultimoEnvioIR       = 0;
uint32_t modoPressionadoEm   = 0;
bool     modoSegurado        = false;
bool     salvarPendente      = false;
uint32_t salvarEm            = 0;
float    ultimaBruta         = NAN;
char     mensagem[24]        = "";
uint32_t mensagemEm          = 0;

// ---------------- Utilidades ----------------
void avisar(const char* txt) {
  strncpy(mensagem, txt, sizeof(mensagem) - 1);
  mensagem[sizeof(mensagem) - 1] = '\0';
  mensagemEm = millis();
  Serial.println(txt);
}

// Grava na NVS com atraso, para não gastar a flash a cada toque de botão.
void agendarSalvar() {
  salvarPendente = true;
  salvarEm = millis();
}

void salvarPreferencias() {
  prefs.putFloat("limite", termostato.limite());
  prefs.putUChar("modelo", modeloGree);
  prefs.putBool("auto", termostato.automatico());
  prefs.putUChar("modo", (uint8_t)termostato.modo());
  salvarPendente = false;
}

void carregarPreferencias() {
  prefs.begin("termostato", false);
  termostato.definirLimite(prefs.getFloat("limite", LIMITE_PADRAO_C));
  uint8_t m = prefs.getUChar("modelo", GREE_MODELO_PADRAO);
  modeloGree = (m >= 1 && m <= 3) ? m : GREE_MODELO_PADRAO;
  termostato.setAutomatico(prefs.getBool("auto", true));
  termostato.setModo(prefs.getUChar("modo", 0) == 1 ? ModoClima::AQUECER : ModoClima::RESFRIAR);
}

// ---------------- IR ----------------
void transmitir(Acao acao) {
  if (acao == Acao::NENHUMA) return;
  irrecv.disableIRIn();  // não captar o próprio sinal
  ac.setModel((gree_ac_remote_model_t)modeloGree);
  if (acao == Acao::LIGAR) {
    ac.on();
    ac.setMode(termostato.modo() == ModoClima::AQUECER ? kGreeHeat : kGreeCool);
    ac.setTemp(termostato.tempAlvoAC());
    ac.setFan(GREE_VENTILADOR);
  } else {
    ac.off();
  }
  ac.send();
  ultimoEnvioIR = millis();
  irrecv.enableIRIn();
  Serial.printf("[IR] %s (%s) modelo %s alvo %u C\n", nomeAcao(acao),
                nomeOrigem(termostato.ultimaOrigem()), nomeModeloGree(modeloGree),
                termostato.tempAlvoAC());
}

// Captou o controle original? Atualiza o estado suposto (malha aberta).
void verificarReceptor() {
  if (!irrecv.decode(&resultadoIR)) return;
  if (millis() - ultimoEnvioIR < ECO_IR_MS) {
    irrecv.resume();
    return;
  }
  if (resultadoIR.decode_type == decode_type_t::GREE) {
    decodificador.setRaw(resultadoIR.state);
    bool ligado = decodificador.getPower();
    termostato.sincronizarControle(ligado, millis());
    avisar(ligado ? "Controle: LIGOU" : "Controle: DESLIGOU");
  }
  irrecv.resume();
}

// ---------------- Sensor (não bloqueante) ----------------
void atualizarSensor() {
  uint32_t agora = millis();
  if (!conversaoPendente && agora - ultimaLeitura >= LEITURA_SENSOR_MS) {
    sensores.requestTemperatures();  // com setWaitForConversion(false) retorna na hora
    conversaoPendente = true;
    conversaoEm = agora;
    ultimaLeitura = agora;
  }
  if (conversaoPendente && agora - conversaoEm >= CONVERSAO_DS18B20_MS) {
    conversaoPendente = false;
    ultimaBruta = sensores.getTempCByIndex(0);
    Rejeicao r = filtro.amostra(ultimaBruta, agora);
    if (r != Rejeicao::NENHUMA) Serial.printf("[DS18B20] leitura %.2f rejeitada: %s\n", ultimaBruta, nomeRejeicao(r));
  }
}

// ---------------- Botões ----------------
void atualizarBotoes() {
  uint32_t agora = millis();
  btnMais.atualiza(digitalRead(PIN_BTN_MAIS), agora);
  btnMenos.atualiza(digitalRead(PIN_BTN_MENOS), agora);
  btnModo.atualiza(digitalRead(PIN_BTN_MODO), agora);

  if (btnMais.pressionou()) { termostato.ajustarLimite(+1); agendarSalvar(); }
  if (btnMenos.pressionou()) { termostato.ajustarLimite(-1); agendarSalvar(); }

  if (btnModo.pressionou()) {
    modoPressionadoEm = agora;
    modoSegurado = false;
  }
  if (!btnModo.estado()) {  // ainda pressionado
    if (!modoSegurado && agora - modoPressionadoEm >= SEGURAR_MODO_MS) {
      modoSegurado = true;  // segurou: liga/desliga manual
      Acao a = termostato.pedirManual(!termostato.acLigado(), agora);
      if (a == Acao::NENHUMA) avisar("Aguarde compressor");
      transmitir(a);
    }
  } else if (modoPressionadoEm != 0) {  // soltou
    if (!modoSegurado) {
      termostato.setAutomatico(!termostato.automatico());
      avisar(termostato.automatico() ? "Modo AUTO" : "Modo MANUAL");
      agendarSalvar();
    }
    modoPressionadoEm = 0;
  }
}

// ---------------- Web ----------------
static const char PAGINA[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Termostato IR</title>
<style>
body{font-family:system-ui,sans-serif;background:#10141a;color:#e8edf3;margin:0;padding:16px;max-width:520px;margin:auto}
h1{font-size:1.2rem;margin:0 0 12px}.card{background:#1b222c;border-radius:12px;padding:16px;margin-bottom:12px}
.temp{font-size:3.2rem;font-weight:700}.sub{color:#93a1b3;font-size:.9rem}.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
button,select,input{font-size:1rem;border-radius:8px;border:0;padding:10px 14px;background:#2c3644;color:#e8edf3}
button.on{background:#1f8f5f}button.off{background:#a33}input{width:80px}
.tag{display:inline-block;padding:2px 8px;border-radius:999px;background:#2c3644;font-size:.8rem}
</style></head><body>
<h1>Termostato IR &middot; Gree</h1>
<div class="card"><div class="temp" id="t">--</div><div class="sub" id="s">carregando...</div></div>
<div class="card"><div class="sub">Limite</div>
<div class="row"><button onclick="ajusta(-0.5)">&minus;</button><input id="lim" type="number" step="0.5" min="16" max="30">
<button onclick="ajusta(0.5)">+</button><button onclick="envia('/api/setpoint','valor='+lim.value)">Salvar</button></div></div>
<div class="card"><div class="sub">Ar-condicionado <span class="tag">estado suposto</span></div>
<div class="row"><span id="ac" style="font-size:1.4rem">--</span>
<button class="on" onclick="envia('/api/power','ligado=1')">Ligar</button><button class="off" onclick="envia('/api/power','ligado=0')">Desligar</button></div>
<div class="sub" id="ult"></div></div>
<div class="card"><div class="row">
<label><input type="checkbox" id="auto" style="width:auto" onchange="envia('/api/auto','ativo='+(this.checked?1:0))"> Automático</label>
<select id="modo" onchange="envia('/api/mode','modo='+this.value)"><option value="resfriar">Resfriar</option><option value="aquecer">Aquecer</option></select>
<select id="modelo" onchange="envia('/api/model','modelo='+this.value)"><option>YAW1F</option><option>YBOFB</option><option>YX1FSF</option></select>
</div><div class="sub" id="info"></div></div>
<script>
let editando=false;lim.onfocus=()=>editando=true;lim.onblur=()=>editando=false;
function ajusta(d){lim.value=(parseFloat(lim.value||24)+d).toFixed(1);envia('/api/setpoint','valor='+lim.value)}
async function envia(u,b){const r=await fetch(u,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:b});
const j=await r.json();if(!r.ok)alert(j.erro||'erro');mostra(j.estado||j)}
function mostra(e){if(!e||e.limite===undefined)return;
t.textContent=e.temperatura===null?'sensor?':e.temperatura.toFixed(1)+' °C';
s.textContent='limite '+e.limite.toFixed(1)+' ± '+e.histerese.toFixed(1)+' °C · '+(e.automatico?'auto':'manual');
if(!editando)lim.value=e.limite.toFixed(1);ac.textContent=e.acLigado?'LIGADO':'DESLIGADO';
const u=e.ultimoComando;ult.textContent=u.haSegundos<0?'nenhum comando ainda':'último: '+u.acao+' ('+u.origem+') há '+u.haSegundos+' s'+
(e.bloqueioSegundos>0?' · próximo liberado em '+e.bloqueioSegundos+' s':'')+(e.aguardandoIntervalo?' · aguardando compressor':'');
auto.checked=e.automatico;modo.value=e.modo;modelo.value=e.modeloGree;
info.textContent='alvo AC '+e.tempAlvoAC+' °C · RSSI '+e.rssi+' dBm · heap '+e.heapLivre+' · rejeitadas '+e.leiturasRejeitadas}
async function atualiza(){try{const r=await fetch('/api/state');mostra(await r.json())}catch(_){s.textContent='sem conexão'}}
atualiza();setInterval(atualiza,2000);
</script></body></html>)HTML";

size_t montarEstado(char* buf, size_t tam) {
  uint32_t agora = millis();
  bool ok = filtro.valido(agora);
  EstadoApi e;
  e.sensorOk = ok;
  e.temperatura = ok ? filtro.valor() : NAN;
  e.limite = termostato.limite();
  e.histerese = termostato.config().histerese;
  e.modo = nomeModo(termostato.modo());
  e.automatico = termostato.automatico();
  e.acLigado = termostato.acLigado();
  e.tempAlvoAC = termostato.tempAlvoAC();
  e.ultimoComando = nomeAcao(termostato.ultimaAcao());
  e.origemComando = nomeOrigem(termostato.ultimaOrigem());
  e.ultimoComandoHaS = termostato.houveComando() ? (int32_t)((agora - termostato.ultimoComandoEm()) / 1000) : -1;
  e.bloqueioS = (termostato.bloqueioRestante(agora) + 999) / 1000;
  e.aguardando = termostato.aguardandoIntervalo();
  e.modeloGree = nomeModeloGree(modeloGree);
  e.leiturasRejeitadas = filtro.rejeitadas();
  e.rssi = WiFi.RSSI();
  e.uptimeS = agora / 1000;
  e.heapLivre = ESP.getFreeHeap();
  return montarJsonEstado(buf, tam, e);
}

void responderEstado(int codigo = 200) {
  char json[640];
  if (montarEstado(json, sizeof(json)) == 0) {
    server.send(500, "application/json", "{\"erro\":\"json\"}");
    return;
  }
  server.send(codigo, "application/json", json);
}

void responderErro(const char* msg) {
  char esc[96], json[128];
  escaparJson(msg, esc, sizeof(esc));
  snprintf(json, sizeof(json), "{\"erro\":\"%s\"}", esc);
  server.send(400, "application/json", json);
}

// Lê um parâmetro de formulário/query; se não houver, tenta o corpo JSON.
bool argNumero(const char* nome, const char* chaveJson, float* out) {
  if (server.hasArg(nome)) return lerNumero(server.arg(nome).c_str(), out);
  if (server.hasArg("plain")) return extrairNumeroJson(server.arg("plain").c_str(), chaveJson, out);
  return false;
}

void rotaSetpoint() {
  float v;
  if (!argNumero("valor", "limite", &v)) return responderErro("informe valor (ex.: valor=24.5)");
  if (!termostato.definirLimite(v)) return responderErro("limite fora da faixa 16..30 C");
  agendarSalvar();
  responderEstado();
}

void rotaAuto() {
  bool b;
  if (!lerBool(server.arg("ativo").c_str(), &b)) return responderErro("informe ativo=1|0");
  termostato.setAutomatico(b);
  agendarSalvar();
  responderEstado();
}

void rotaPower() {
  bool b;
  if (!lerBool(server.arg("ligado").c_str(), &b)) return responderErro("informe ligado=1|0");
  if (b == termostato.acLigado()) return responderEstado();
  Acao a = termostato.pedirManual(b, millis());
  if (a == Acao::NENHUMA) return responderErro("aguarde o tempo minimo entre comandos (compressor)");
  transmitir(a);
  responderEstado();
}

void rotaModo() {
  String m = server.arg("modo");
  if (m == "resfriar") termostato.setModo(ModoClima::RESFRIAR);
  else if (m == "aquecer") termostato.setModo(ModoClima::AQUECER);
  else return responderErro("modo deve ser resfriar ou aquecer");
  agendarSalvar();
  responderEstado();
}

void rotaModelo() {
  uint8_t m = lerModeloGree(server.arg("modelo").c_str());
  if (m == 0) return responderErro("modelo deve ser YAW1F, YBOFB ou YX1FSF");
  modeloGree = m;
  agendarSalvar();
  responderEstado();
}

void iniciarServidor() {
  server.on("/", HTTP_GET, []() { server.send(200, "text/html; charset=utf-8", PAGINA); });
  server.on("/api/state", HTTP_GET, []() { responderEstado(); });
  server.on("/api/setpoint", HTTP_POST, rotaSetpoint);
  server.on("/api/auto", HTTP_POST, rotaAuto);
  server.on("/api/power", HTTP_POST, rotaPower);
  server.on("/api/mode", HTTP_POST, rotaModo);
  server.on("/api/model", HTTP_POST, rotaModelo);
  server.onNotFound([]() { server.send(404, "application/json", "{\"erro\":\"rota inexistente\"}"); });
  server.begin();
  servidorIniciado = true;
}

// Wi-Fi não bloqueante: tenta de novo a cada WIFI_RETRY_MS, nunca trava o loop.
void garantirWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!mdnsOk && MDNS.begin(MDNS_NOME)) {
      MDNS.addService("http", "tcp", 80);
      mdnsOk = true;
      Serial.printf("[WiFi] http://%s  (http://%s.local)\n", WiFi.localIP().toString().c_str(), MDNS_NOME);
    }
    return;
  }
  if (ultimaTentativaWiFi != 0 && millis() - ultimaTentativaWiFi < WIFI_RETRY_MS) return;
  ultimaTentativaWiFi = millis();
  mdnsOk = false;
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
}

// ---------------- OLED ----------------
void desenhar() {
  if (!oledOk) return;
  uint32_t agora = millis();
  display.clearDisplay();
  display.setTextColor(WHITE);

  // Temperatura grande
  display.setTextSize(2);
  display.setCursor(0, 0);
  if (filtro.valido(agora)) display.printf("%.1f", filtro.valor());
  else display.print("--.-");
  display.setTextSize(1);
  display.print(" C");

  // AUTO/MAN no canto
  display.setCursor(104, 0);
  display.print(termostato.automatico() ? "AUTO" : "MAN");
  display.setCursor(104, 8);
  display.print(termostato.modo() == ModoClima::AQUECER ? "AQU" : "FRI");

  // Limite
  display.setCursor(0, 20);
  display.printf("Limite %.1f +-%.1f", termostato.limite(), termostato.config().histerese);

  // AC suposto + bloqueio
  display.setCursor(0, 31);
  display.printf("AC: %s", termostato.acLigado() ? "LIGADO" : "DESLIGADO");
  uint32_t bloq = termostato.bloqueioRestante(agora);
  if (bloq > 0) display.printf(" %lus", (unsigned long)((bloq + 999) / 1000));

  // Último comando (ou aviso recente)
  display.setCursor(0, 42);
  if (mensagem[0] && agora - mensagemEm < 3000) {
    display.print(mensagem);
  } else if (termostato.houveComando()) {
    uint32_t ha = (agora - termostato.ultimoComandoEm()) / 1000;
    display.printf("Ult: %s %s", nomeAcao(termostato.ultimaAcao()), nomeOrigem(termostato.ultimaOrigem()));
    display.setCursor(0, 50);
    if (ha < 60) display.printf("ha %lus", (unsigned long)ha);
    else display.printf("ha %lumin", (unsigned long)(ha / 60));
  } else {
    display.print("Ult: nenhum comando");
  }

  // Rodapé: IP ou status
  display.setCursor(0, 57);
  if (!filtro.valido(agora)) display.print("ERRO SENSOR DS18B20");
  else if (WiFi.status() == WL_CONNECTED) display.print(WiFi.localIP());
  else display.print("conectando Wi-Fi...");
  display.display();
}

// ---------------- Setup / loop ----------------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BTN_MAIS, INPUT_PULLUP);
  pinMode(PIN_BTN_MENOS, INPUT_PULLUP);
  pinMode(PIN_BTN_MODO, INPUT_PULLUP);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  oledOk = display.begin(SSD1306_SWITCHCAPVCC, OLED_ENDERECO);
  if (!oledOk) Serial.println(F("OLED nao encontrada (confira fios e endereco). Seguindo sem tela."));
  else { display.clearDisplay(); display.display(); }

  carregarPreferencias();

  sensores.begin();
  sensores.setResolution(12);
  sensores.setWaitForConversion(false);
  if (sensores.getDeviceCount() == 0) Serial.println(F("DS18B20 nao encontrado no GPIO13."));

  ac.begin();
  ac.setModel((gree_ac_remote_model_t)modeloGree);
  irrecv.enableIRIn();

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(MDNS_NOME);
  iniciarServidor();  // o WebServer pode subir antes do Wi-Fi conectar
}

void loop() {
  uint32_t agora = millis();
  garantirWiFi();
  if (servidorIniciado) server.handleClient();

  atualizarSensor();
  verificarReceptor();
  atualizarBotoes();

  bool ok = filtro.valido(agora);
  transmitir(termostato.avaliar(ok, ok ? filtro.valor() : NAN, agora));

  if (salvarPendente && agora - salvarEm >= 3000) salvarPreferencias();

  if (agora - ultimoFrame >= FRAME_MS) {
    ultimoFrame = agora;
    desenhar();
  }
}
