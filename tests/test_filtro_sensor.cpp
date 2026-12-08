#include <math.h>

#include "filtro_sensor.h"
#include "unity.h"

void setUp() {}
void tearDown() {}

static void test_sem_leitura_e_invalido() {
  FiltroSensor f;
  TEST_ASSERT_FALSE(f.valido(0));
  TEST_ASSERT_TRUE(isnan(f.valor()));
}

static void test_leitura_normal_e_aceita() {
  FiltroSensor f;
  TEST_ASSERT_EQUAL(Rejeicao::NENHUMA, f.amostra(24.5f, 1000));
  TEST_ASSERT_TRUE(f.valido(1000));
  TEST_ASSERT_EQUAL_FLOAT(24.5f, f.valor());
  TEST_ASSERT_EQUAL_UINT32(1, f.aceitas());
}

static void test_menos_127_desconectado_e_rejeitado() {
  FiltroSensor f;
  TEST_ASSERT_EQUAL(Rejeicao::DESCONECTADO, f.amostra(-127.0f, 0));
  TEST_ASSERT_FALSE(f.valido(0));
  f.amostra(24.0f, 1000);
  TEST_ASSERT_EQUAL(Rejeicao::DESCONECTADO, f.amostra(-127.0f, 2000));
  TEST_ASSERT_EQUAL_FLOAT(24.0f, f.valor());  // média não é contaminada
  TEST_ASSERT_EQUAL_UINT32(2, f.rejeitadas());
}

static void test_85_de_reset_e_rejeitado() {
  FiltroSensor f;
  TEST_ASSERT_EQUAL(Rejeicao::RESET_85, f.amostra(85.0f, 0));  // primeira leitura após ligar
  f.amostra(25.0f, 1000);
  TEST_ASSERT_EQUAL(Rejeicao::RESET_85, f.amostra(85.0f, 2000));  // queda de alimentação
  TEST_ASSERT_EQUAL_FLOAT(25.0f, f.valor());
  TEST_ASSERT_EQUAL(Rejeicao::RESET_85, f.ultimaRejeicao());
}

static void test_85_aceito_se_temperatura_ja_estava_perto() {
  FiltroSensor f;
  f.amostra(83.0f, 0);
  f.amostra(84.5f, 1000);
  TEST_ASSERT_EQUAL(Rejeicao::NENHUMA, f.amostra(85.0f, 2000));
}

static void test_valor_perto_de_85_nao_e_confundido() {
  FiltroSensor f;
  f.amostra(80.0f, 0);
  TEST_ASSERT_EQUAL(Rejeicao::NENHUMA, f.amostra(85.0625f, 1000));
}

static void test_nan_e_fora_da_faixa() {
  FiltroSensor f;
  TEST_ASSERT_EQUAL(Rejeicao::NAO_NUMERO, f.amostra(NAN, 0));
  TEST_ASSERT_EQUAL(Rejeicao::NAO_NUMERO, f.amostra(INFINITY, 0));
  TEST_ASSERT_EQUAL(Rejeicao::FORA_FAIXA, f.amostra(130.0f, 0));
  TEST_ASSERT_EQUAL(Rejeicao::FORA_FAIXA, f.amostra(-60.0f, 0));
  TEST_ASSERT_FALSE(f.valido(0));
}

static void test_media_movel_de_5() {
  FiltroSensor f;
  const float leituras[] = {24.0f, 24.5f, 25.0f, 25.5f, 26.0f, 26.5f};
  for (int i = 0; i < 6; i++) f.amostra(leituras[i], (uint32_t)i * 1000);
  // janela com as 5 últimas: 24,5..26,5 -> média 25,5
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 25.5f, f.valor());
}

static void test_salto_isolado_e_rejeitado() {
  FiltroSensor f;
  f.amostra(24.0f, 0);
  TEST_ASSERT_EQUAL(Rejeicao::SALTO, f.amostra(40.0f, 1000));
  TEST_ASSERT_EQUAL(Rejeicao::NENHUMA, f.amostra(24.2f, 2000));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 24.1f, f.valor());
}

static void test_salto_que_se_repete_vira_novo_patamar() {
  FiltroSensor f;
  f.amostra(24.0f, 0);
  TEST_ASSERT_EQUAL(Rejeicao::SALTO, f.amostra(35.0f, 1000));
  TEST_ASSERT_EQUAL(Rejeicao::SALTO, f.amostra(35.2f, 2000));
  TEST_ASSERT_EQUAL(Rejeicao::NENHUMA, f.amostra(35.1f, 3000));
  // média antiga descartada
  TEST_ASSERT_EQUAL_FLOAT(35.1f, f.valor());
}

static void test_saltos_incoerentes_nao_viram_patamar() {
  FiltroSensor f;
  f.amostra(24.0f, 0);
  TEST_ASSERT_EQUAL(Rejeicao::SALTO, f.amostra(40.0f, 1000));
  TEST_ASSERT_EQUAL(Rejeicao::SALTO, f.amostra(60.0f, 2000));
  TEST_ASSERT_EQUAL(Rejeicao::SALTO, f.amostra(10.0f, 3000));
  TEST_ASSERT_EQUAL_FLOAT(24.0f, f.valor());
}

static void test_validade_expira_sem_leitura_boa() {
  FiltroSensor f;
  f.amostra(24.0f, 1000);
  TEST_ASSERT_TRUE(f.valido(31000));
  TEST_ASSERT_FALSE(f.valido(31001));
  f.amostra(-127.0f, 20000);  // rejeitada não renova a validade
  TEST_ASSERT_FALSE(f.valido(31001));
}

static void test_validade_sobrevive_ao_overflow() {
  FiltroSensor f;
  const uint32_t t0 = 0xFFFFFFFFUL - 1000UL;
  f.amostra(24.0f, t0);
  TEST_ASSERT_TRUE(f.valido((uint32_t)(t0 + 10000U)));  // já deu a volta
}

static void test_reset_limpa_tudo() {
  FiltroSensor f;
  f.amostra(24.0f, 0);
  f.amostra(-127.0f, 0);
  f.reset();
  TEST_ASSERT_FALSE(f.valido(0));
  TEST_ASSERT_EQUAL_UINT32(0, f.aceitas());
  TEST_ASSERT_EQUAL_UINT32(0, f.rejeitadas());
}

static void test_nome_rejeicao() {
  TEST_ASSERT_EQUAL_STRING("ok", nomeRejeicao(Rejeicao::NENHUMA));
  TEST_ASSERT_EQUAL_STRING("desconectado (-127)", nomeRejeicao(Rejeicao::DESCONECTADO));
  TEST_ASSERT_EQUAL_STRING("reset (85)", nomeRejeicao(Rejeicao::RESET_85));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sem_leitura_e_invalido);
  RUN_TEST(test_leitura_normal_e_aceita);
  RUN_TEST(test_menos_127_desconectado_e_rejeitado);
  RUN_TEST(test_85_de_reset_e_rejeitado);
  RUN_TEST(test_85_aceito_se_temperatura_ja_estava_perto);
  RUN_TEST(test_valor_perto_de_85_nao_e_confundido);
  RUN_TEST(test_nan_e_fora_da_faixa);
  RUN_TEST(test_media_movel_de_5);
  RUN_TEST(test_salto_isolado_e_rejeitado);
  RUN_TEST(test_salto_que_se_repete_vira_novo_patamar);
  RUN_TEST(test_saltos_incoerentes_nao_viram_patamar);
  RUN_TEST(test_validade_expira_sem_leitura_boa);
  RUN_TEST(test_validade_sobrevive_ao_overflow);
  RUN_TEST(test_reset_limpa_tudo);
  RUN_TEST(test_nome_rejeicao);
  return UNITY_END();
}
