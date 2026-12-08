#include <math.h>

#include "termostato.h"
#include "unity.h"

void setUp() {}
void tearDown() {}

static ConfigTermostato cfgPadrao() {
  ConfigTermostato c;
  c.histerese = 0.5f;
  c.intervaloMinMs = 180000UL;
  c.falhaSensorMs = 300000UL;
  return c;
}

static const uint32_t MIN = 60000UL;

// ---------- histerese (resfriar) ----------
static void test_estado_inicial_desligado_sem_comando() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_FALSE(t.acLigado());
  TEST_ASSERT_FALSE(t.houveComando());
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.ultimaAcao());
  TEST_ASSERT_EQUAL_FLOAT(24.0f, t.limite());
  TEST_ASSERT_TRUE(t.automatico());
}

static void test_primeiro_comando_sai_na_hora() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.avaliar(true, 25.0f, 1000));
  TEST_ASSERT_TRUE(t.acLigado());
  TEST_ASSERT_EQUAL(Origem::AUTO, t.ultimaOrigem());
  TEST_ASSERT_EQUAL_UINT32(1000, t.ultimoComandoEm());
}

static void test_dentro_da_banda_morta_nao_faz_nada() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 24.5f, 0));  // exatamente limite+hist: não liga
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 23.6f, 10));
  TEST_ASSERT_FALSE(t.acLigado());
}

static void test_liga_acima_e_desliga_abaixo_da_histerese() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.avaliar(true, 24.6f, 0));
  // esfriando, ainda dentro da banda: mantém ligado
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 24.0f, 4 * MIN));
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 23.5f, 5 * MIN));  // exatamente limite-hist
  TEST_ASSERT_TRUE(t.acLigado());
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.avaliar(true, 23.4f, 6 * MIN));
  TEST_ASSERT_FALSE(t.acLigado());
}

static void test_sem_oscilacao_perto_do_limite() {
  Termostato t(cfgPadrao(), 24.0f);
  int comandos = 0;
  // ruído de ±0,3 °C em volta do limite por 1 h: nenhum comando
  for (uint32_t s = 0; s < 3600; s += 5) {
    float temp = 24.0f + ((s / 5) % 2 ? 0.3f : -0.3f);
    if (t.avaliar(true, temp, s * 1000UL) != Acao::NENHUMA) comandos++;
  }
  TEST_ASSERT_EQUAL(0, comandos);
}

// ---------- tempo mínimo entre comandos ----------
static void test_tempo_minimo_segura_desligamento() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.avaliar(true, 26.0f, 0));
  // esfriou rápido demais: deveria desligar, mas só após 3 min
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 22.0f, 1 * MIN));
  TEST_ASSERT_TRUE(t.aguardandoIntervalo());
  TEST_ASSERT_EQUAL_UINT32(2 * MIN, t.bloqueioRestante(1 * MIN));
  TEST_ASSERT_TRUE(t.acLigado());
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 22.0f, 3 * MIN - 1));
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.avaliar(true, 22.0f, 3 * MIN));
  TEST_ASSERT_FALSE(t.aguardandoIntervalo());
}

static void test_aguardando_some_se_temperatura_volta_para_banda() {
  Termostato t(cfgPadrao(), 24.0f);
  t.avaliar(true, 26.0f, 0);
  t.avaliar(true, 23.0f, MIN);
  TEST_ASSERT_TRUE(t.aguardandoIntervalo());
  t.avaliar(true, 24.0f, MIN + 1000);
  TEST_ASSERT_FALSE(t.aguardandoIntervalo());
}

static void test_bloqueio_restante_zero_quando_liberado() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_EQUAL_UINT32(0, t.bloqueioRestante(0));
  t.avaliar(true, 26.0f, 1000);
  TEST_ASSERT_EQUAL_UINT32(180000UL - 500, t.bloqueioRestante(1500));
  TEST_ASSERT_EQUAL_UINT32(0, t.bloqueioRestante(1000 + 180000UL));
}

static void test_tempo_minimo_sobrevive_ao_overflow_do_millis() {
  Termostato t(cfgPadrao(), 24.0f);
  const uint32_t quaseEstouro = 0xFFFFFFFFUL - 30000UL;
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.avaliar(true, 26.0f, quaseEstouro));
  // 1 min depois (millis já deu a volta): ainda bloqueado
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 20.0f, quaseEstouro + MIN));
  // 3 min depois: libera
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.avaliar(true, 20.0f, quaseEstouro + 3 * MIN));
}

// ---------- manual ----------
static void test_manual_liga_e_respeita_intervalo() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.pedirManual(true, 0));
  TEST_ASSERT_EQUAL(Origem::MANUAL, t.ultimaOrigem());
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.pedirManual(false, MIN));  // bloqueado
  TEST_ASSERT_TRUE(t.acLigado());
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.pedirManual(false, 3 * MIN));
}

static void test_manual_no_mesmo_estado_nao_reenvia() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.pedirManual(false, 0));
  TEST_ASSERT_FALSE(t.houveComando());
}

static void test_modo_manual_desativa_automatico() {
  Termostato t(cfgPadrao(), 24.0f);
  t.setAutomatico(false);
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 30.0f, 0));
  TEST_ASSERT_FALSE(t.acLigado());
  t.setAutomatico(true);
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.avaliar(true, 30.0f, 1000));
}

// ---------- modo aquecer ----------
static void test_modo_aquecer_inverte_sentido() {
  Termostato t(cfgPadrao(), 22.0f);
  t.setModo(ModoClima::AQUECER);
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 23.0f, 0));
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.avaliar(true, 21.4f, 1000));
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 22.4f, 4 * MIN));
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.avaliar(true, 22.6f, 5 * MIN));
}

// ---------- falha do sensor ----------
static void test_sensor_invalido_nao_comanda() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(false, 0.0f, 0));
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, NAN, 1000));
  TEST_ASSERT_FALSE(t.acLigado());
}

static void test_falha_prolongada_do_sensor_desliga_ac() {
  Termostato t(cfgPadrao(), 24.0f);
  t.avaliar(true, 27.0f, 0);  // liga
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(false, 0, 10 * MIN));       // começa a falha
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(false, 0, 14 * MIN));       // 4 min de falha
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.avaliar(false, 0, 15 * MIN));      // 5 min: desliga
  TEST_ASSERT_EQUAL(Origem::FALHA_SENSOR, t.ultimaOrigem());
  TEST_ASSERT_FALSE(t.acLigado());
}

static void test_sensor_que_volta_zera_contagem_de_falha() {
  Termostato t(cfgPadrao(), 24.0f);
  t.avaliar(true, 27.0f, 0);
  t.avaliar(false, 0, 10 * MIN);
  t.avaliar(true, 24.0f, 13 * MIN);  // voltou (dentro da banda)
  t.avaliar(false, 0, 14 * MIN);     // nova falha começa aqui
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(false, 0, 18 * MIN));
  TEST_ASSERT_TRUE(t.acLigado());
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.avaliar(false, 0, 19 * MIN));
}

// ---------- controle original (receptor IR) ----------
static void test_controle_original_atualiza_estado_suposto() {
  Termostato t(cfgPadrao(), 24.0f);
  t.sincronizarControle(true, 5000);
  TEST_ASSERT_TRUE(t.acLigado());
  TEST_ASSERT_EQUAL(Origem::CONTROLE, t.ultimaOrigem());
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.ultimaAcao());
  // conta como comando: protege o compressor também contra o termostato
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 20.0f, 5000 + MIN));
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.avaliar(true, 20.0f, 5000 + 3 * MIN));
}

static void test_controle_sem_mudanca_nao_reinicia_intervalo() {
  Termostato t(cfgPadrao(), 24.0f);
  t.avaliar(true, 26.0f, 0);          // liga em t=0
  t.sincronizarControle(true, 2 * MIN);  // alguém só mudou a temperatura no controle
  TEST_ASSERT_EQUAL_UINT32(0, t.ultimoComandoEm());
  TEST_ASSERT_EQUAL(Acao::DESLIGAR, t.avaliar(true, 20.0f, 3 * MIN));
}

// ---------- limite ----------
static void test_definir_limite_valida_faixa() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_TRUE(t.definirLimite(16.0f));
  TEST_ASSERT_TRUE(t.definirLimite(30.0f));
  TEST_ASSERT_FALSE(t.definirLimite(15.0f));
  TEST_ASSERT_FALSE(t.definirLimite(31.0f));
  TEST_ASSERT_FALSE(t.definirLimite(NAN));
  TEST_ASSERT_FALSE(t.definirLimite(INFINITY));
  TEST_ASSERT_EQUAL_FLOAT(30.0f, t.limite());  // inválidos não mudam nada
}

static void test_definir_limite_arredonda_para_meio_grau() {
  Termostato t(cfgPadrao(), 24.0f);
  TEST_ASSERT_TRUE(t.definirLimite(23.3f));
  TEST_ASSERT_EQUAL_FLOAT(23.5f, t.limite());
  TEST_ASSERT_TRUE(t.definirLimite(23.2f));
  TEST_ASSERT_EQUAL_FLOAT(23.0f, t.limite());
  TEST_ASSERT_TRUE(t.definirLimite(15.8f));  // arredonda para 16, dentro da faixa
  TEST_ASSERT_EQUAL_FLOAT(16.0f, t.limite());
}

static void test_ajustar_limite_satura_nas_pontas() {
  Termostato t(cfgPadrao(), 29.5f);
  t.ajustarLimite(+1);
  TEST_ASSERT_EQUAL_FLOAT(30.0f, t.limite());
  t.ajustarLimite(+1);
  TEST_ASSERT_EQUAL_FLOAT(30.0f, t.limite());
  t.ajustarLimite(-100);
  TEST_ASSERT_EQUAL_FLOAT(16.0f, t.limite());
  t.ajustarLimite(-1);
  TEST_ASSERT_EQUAL_FLOAT(16.0f, t.limite());
}

static void test_limite_inicial_fora_da_faixa_e_saturado() {
  Termostato a(cfgPadrao(), 40.0f);
  TEST_ASSERT_EQUAL_FLOAT(30.0f, a.limite());
  Termostato b(cfgPadrao(), NAN);
  TEST_ASSERT_TRUE(isfinite(b.limite()));
}

static void test_temp_alvo_ac_arredonda_e_satura() {
  Termostato t(cfgPadrao(), 24.5f);
  TEST_ASSERT_EQUAL_UINT8(25, t.tempAlvoAC());  // roundf: 24,5 -> 25
  t.definirLimite(24.0f);
  TEST_ASSERT_EQUAL_UINT8(24, t.tempAlvoAC());
  t.definirLimite(16.0f);
  TEST_ASSERT_EQUAL_UINT8(16, t.tempAlvoAC());
}

static void test_mudar_limite_reavalia_histerese() {
  Termostato t(cfgPadrao(), 26.0f);
  TEST_ASSERT_EQUAL(Acao::NENHUMA, t.avaliar(true, 25.0f, 0));
  t.definirLimite(24.0f);  // usuário baixou o limite no dashboard
  TEST_ASSERT_EQUAL(Acao::LIGAR, t.avaliar(true, 25.0f, 1000));
}

static void test_nomes() {
  TEST_ASSERT_EQUAL_STRING("LIGAR", nomeAcao(Acao::LIGAR));
  TEST_ASSERT_EQUAL_STRING("DESLIGAR", nomeAcao(Acao::DESLIGAR));
  TEST_ASSERT_EQUAL_STRING("NENHUMA", nomeAcao(Acao::NENHUMA));
  TEST_ASSERT_EQUAL_STRING("controle", nomeOrigem(Origem::CONTROLE));
  TEST_ASSERT_EQUAL_STRING("falha_sensor", nomeOrigem(Origem::FALHA_SENSOR));
  TEST_ASSERT_EQUAL_STRING("aquecer", nomeModo(ModoClima::AQUECER));
  TEST_ASSERT_EQUAL_STRING("resfriar", nomeModo(ModoClima::RESFRIAR));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_estado_inicial_desligado_sem_comando);
  RUN_TEST(test_primeiro_comando_sai_na_hora);
  RUN_TEST(test_dentro_da_banda_morta_nao_faz_nada);
  RUN_TEST(test_liga_acima_e_desliga_abaixo_da_histerese);
  RUN_TEST(test_sem_oscilacao_perto_do_limite);
  RUN_TEST(test_tempo_minimo_segura_desligamento);
  RUN_TEST(test_aguardando_some_se_temperatura_volta_para_banda);
  RUN_TEST(test_bloqueio_restante_zero_quando_liberado);
  RUN_TEST(test_tempo_minimo_sobrevive_ao_overflow_do_millis);
  RUN_TEST(test_manual_liga_e_respeita_intervalo);
  RUN_TEST(test_manual_no_mesmo_estado_nao_reenvia);
  RUN_TEST(test_modo_manual_desativa_automatico);
  RUN_TEST(test_modo_aquecer_inverte_sentido);
  RUN_TEST(test_sensor_invalido_nao_comanda);
  RUN_TEST(test_falha_prolongada_do_sensor_desliga_ac);
  RUN_TEST(test_sensor_que_volta_zera_contagem_de_falha);
  RUN_TEST(test_controle_original_atualiza_estado_suposto);
  RUN_TEST(test_controle_sem_mudanca_nao_reinicia_intervalo);
  RUN_TEST(test_definir_limite_valida_faixa);
  RUN_TEST(test_definir_limite_arredonda_para_meio_grau);
  RUN_TEST(test_ajustar_limite_satura_nas_pontas);
  RUN_TEST(test_limite_inicial_fora_da_faixa_e_saturado);
  RUN_TEST(test_temp_alvo_ac_arredonda_e_satura);
  RUN_TEST(test_mudar_limite_reavalia_histerese);
  RUN_TEST(test_nomes);
  return UNITY_END();
}
