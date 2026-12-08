#include <math.h>
#include <string.h>

#include "api_json.h"
#include "unity.h"

void setUp() {}
void tearDown() {}

static EstadoApi exemplo() {
  EstadoApi e;
  e.sensorOk = true;
  e.temperatura = 25.4375f;
  e.limite = 24.5f;
  e.histerese = 0.5f;
  e.modo = "resfriar";
  e.automatico = true;
  e.acLigado = true;
  e.tempAlvoAC = 25;
  e.ultimoComando = "LIGAR";
  e.origemComando = "auto";
  e.ultimoComandoHaS = 42;
  e.bloqueioS = 138;
  e.aguardando = false;
  e.modeloGree = "YAW1F";
  e.leiturasRejeitadas = 3;
  e.rssi = -61;
  e.uptimeS = 3600;
  e.heapLivre = 210000;
  return e;
}

static void test_json_estado_completo() {
  char buf[512];
  size_t n = montarJsonEstado(buf, sizeof(buf), exemplo());
  TEST_ASSERT_EQUAL_size_t(strlen(buf), n);
  TEST_ASSERT_EQUAL_STRING(
      "{\"temperatura\":25.44,\"sensorOk\":true,\"limite\":24.5,\"histerese\":0.5,"
      "\"modo\":\"resfriar\",\"automatico\":true,\"acLigado\":true,\"tempAlvoAC\":25,"
      "\"ultimoComando\":{\"acao\":\"LIGAR\",\"origem\":\"auto\",\"haSegundos\":42},"
      "\"bloqueioSegundos\":138,\"aguardandoIntervalo\":false,\"modeloGree\":\"YAW1F\","
      "\"leiturasRejeitadas\":3,\"rssi\":-61,\"uptime\":3600,\"heapLivre\":210000}",
      buf);
}

static void test_json_sensor_invalido_vira_null() {
  EstadoApi e = exemplo();
  e.sensorOk = false;
  char buf[512];
  TEST_ASSERT_GREATER_THAN(0, (int)montarJsonEstado(buf, sizeof(buf), e));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"temperatura\":null,\"sensorOk\":false"));
}

static void test_json_nan_vira_null() {
  EstadoApi e = exemplo();
  e.temperatura = NAN;
  char buf[512];
  montarJsonEstado(buf, sizeof(buf), e);
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"temperatura\":null"));
  TEST_ASSERT_NULL(strstr(buf, "nan"));
}

static void test_json_nunca_comandou() {
  EstadoApi e = exemplo();
  e.ultimoComando = "NENHUMA";
  e.origemComando = "nenhuma";
  e.ultimoComandoHaS = -1;
  char buf[512];
  montarJsonEstado(buf, sizeof(buf), e);
  TEST_ASSERT_NOT_NULL(strstr(buf, "{\"acao\":\"NENHUMA\",\"origem\":\"nenhuma\",\"haSegundos\":-1}"));
}

static void test_json_buffer_pequeno_retorna_zero() {
  char buf[64];
  TEST_ASSERT_EQUAL_size_t(0, montarJsonEstado(buf, sizeof(buf), exemplo()));
  TEST_ASSERT_EQUAL_STRING("", buf);
}

static void test_json_campo_nulo_vira_texto_vazio() {
  EstadoApi e = exemplo();
  e.modeloGree = nullptr;
  char buf[512];
  TEST_ASSERT_GREATER_THAN(0, (int)montarJsonEstado(buf, sizeof(buf), e));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"modeloGree\":\"\""));
}

static void test_escapar_json() {
  char out[32];
  TEST_ASSERT_TRUE(escaparJson("a\"b\\c\n", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("a\\\"b\\\\c\\n", out);
  TEST_ASSERT_TRUE(escaparJson("\x01", out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("\\u0001", out);
  TEST_ASSERT_FALSE(escaparJson("muito texto para caber", out, 8));
}

static void test_ler_numero() {
  float v = 0;
  TEST_ASSERT_TRUE(lerNumero("24.5", &v));
  TEST_ASSERT_EQUAL_FLOAT(24.5f, v);
  TEST_ASSERT_TRUE(lerNumero("24,5", &v));  // vírgula decimal (pt-BR)
  TEST_ASSERT_EQUAL_FLOAT(24.5f, v);
  TEST_ASSERT_TRUE(lerNumero(" 23 ", &v));
  TEST_ASSERT_EQUAL_FLOAT(23.0f, v);
  TEST_ASSERT_TRUE(lerNumero("-3", &v));
  TEST_ASSERT_EQUAL_FLOAT(-3.0f, v);
}

static void test_ler_numero_rejeita_lixo() {
  float v = 99.0f;
  TEST_ASSERT_FALSE(lerNumero("", &v));
  TEST_ASSERT_FALSE(lerNumero("   ", &v));
  TEST_ASSERT_FALSE(lerNumero("abc", &v));
  TEST_ASSERT_FALSE(lerNumero("24.5C", &v));
  TEST_ASSERT_FALSE(lerNumero("nan", &v));
  TEST_ASSERT_FALSE(lerNumero("inf", &v));
  TEST_ASSERT_FALSE(lerNumero("1e40", &v));  // estoura float
  TEST_ASSERT_FALSE(lerNumero(nullptr, &v));
  TEST_ASSERT_FALSE(lerNumero("123456789012345678901234567890", &v));
  TEST_ASSERT_EQUAL_FLOAT(99.0f, v);
}

static void test_extrair_numero_json() {
  float v = 0;
  TEST_ASSERT_TRUE(extrairNumeroJson("{\"limite\":24.5}", "limite", &v));
  TEST_ASSERT_EQUAL_FLOAT(24.5f, v);
  TEST_ASSERT_TRUE(extrairNumeroJson("{ \"auto\": true, \"limite\" : 22 }", "limite", &v));
  TEST_ASSERT_EQUAL_FLOAT(22.0f, v);
  TEST_ASSERT_TRUE(extrairNumeroJson("{\"limite\":\"23.5\"}", "limite", &v));
  TEST_ASSERT_EQUAL_FLOAT(23.5f, v);
  TEST_ASSERT_TRUE(extrairNumeroJson("{\"limite\":21,\"x\":1}", "limite", &v));
  TEST_ASSERT_EQUAL_FLOAT(21.0f, v);
}

static void test_extrair_numero_json_invalido() {
  float v = 7.0f;
  TEST_ASSERT_FALSE(extrairNumeroJson("{\"limite\":\"abc\"}", "limite", &v));
  TEST_ASSERT_FALSE(extrairNumeroJson("{\"outro\":24}", "limite", &v));
  TEST_ASSERT_FALSE(extrairNumeroJson("{\"limite\" 24}", "limite", &v));
  TEST_ASSERT_FALSE(extrairNumeroJson("{\"limite\":24x}", "limite", &v));
  TEST_ASSERT_FALSE(extrairNumeroJson("{\"limite\":null}", "limite", &v));
  TEST_ASSERT_FALSE(extrairNumeroJson("", "limite", &v));
  TEST_ASSERT_FALSE(extrairNumeroJson(nullptr, "limite", &v));
  TEST_ASSERT_EQUAL_FLOAT(7.0f, v);
}

static void test_ler_bool() {
  bool b = false;
  TEST_ASSERT_TRUE(lerBool("1", &b));
  TEST_ASSERT_TRUE(b);
  TEST_ASSERT_TRUE(lerBool("OFF", &b));
  TEST_ASSERT_FALSE(b);
  TEST_ASSERT_TRUE(lerBool("True", &b));
  TEST_ASSERT_TRUE(b);
  TEST_ASSERT_TRUE(lerBool("nao", &b));
  TEST_ASSERT_FALSE(b);
  TEST_ASSERT_TRUE(lerBool("ligar", &b));
  TEST_ASSERT_TRUE(b);
  TEST_ASSERT_FALSE(lerBool("talvez", &b));
  TEST_ASSERT_FALSE(lerBool("", &b));
  TEST_ASSERT_FALSE(lerBool(nullptr, &b));
}

static void test_modelo_gree() {
  TEST_ASSERT_EQUAL_UINT8(1, lerModeloGree("YAW1F"));
  TEST_ASSERT_EQUAL_UINT8(1, lerModeloGree("yaw1f"));
  TEST_ASSERT_EQUAL_UINT8(2, lerModeloGree("YBOFB"));
  TEST_ASSERT_EQUAL_UINT8(3, lerModeloGree("3"));
  TEST_ASSERT_EQUAL_UINT8(0, lerModeloGree("4"));
  TEST_ASSERT_EQUAL_UINT8(0, lerModeloGree("YAW"));
  TEST_ASSERT_EQUAL_UINT8(0, lerModeloGree(nullptr));
  TEST_ASSERT_EQUAL_STRING("YBOFB", nomeModeloGree(2));
  TEST_ASSERT_EQUAL_STRING("YX1FSF", nomeModeloGree(3));
  TEST_ASSERT_EQUAL_STRING("?", nomeModeloGree(0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_json_estado_completo);
  RUN_TEST(test_json_sensor_invalido_vira_null);
  RUN_TEST(test_json_nan_vira_null);
  RUN_TEST(test_json_nunca_comandou);
  RUN_TEST(test_json_buffer_pequeno_retorna_zero);
  RUN_TEST(test_json_campo_nulo_vira_texto_vazio);
  RUN_TEST(test_escapar_json);
  RUN_TEST(test_ler_numero);
  RUN_TEST(test_ler_numero_rejeita_lixo);
  RUN_TEST(test_extrair_numero_json);
  RUN_TEST(test_extrair_numero_json_invalido);
  RUN_TEST(test_ler_bool);
  RUN_TEST(test_modelo_gree);
  return UNITY_END();
}
