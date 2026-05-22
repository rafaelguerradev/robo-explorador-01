
#include <WiFi.h>
#include <HTTPClient.h>
#include <UrlEncode.h>
#include "DHTesp.h"
#include <ESP32Servo.h>

// ── Credenciais Wi-Fi ────────────────────────────────────────
const char* ssid     = "sua_rede";
const char* password = "sua_senha";

// ── Backend Python (Etapa 03) ────────────────────────────────
// Substitua pelo IP da máquina onde o uvicorn está rodando
const char* BACKEND_URL = "seu_backend_url";
// ── Supabase ────────────────────────────────────────────────
const char* SUPABASE_API_KEY = "sua_api_key";

// ── CallmeBot ────────────────────────────────────────────────
const String phoneNumber = "seu_numero_telefone";
const String apiKey      = "sua_api_key_callmebot";

// ── Pinos ────────────────────────────────────────────────────
#define PIN_DHT           16   // DHT22 – digital
#define PIN_LDR            7   // LDR – ADC1_CH6 (funciona com WiFi)
#define PIN_PIR           13   // PIR – digital '
#define PIN_SERVO         18   // Servo – PWM
#define PIN_LED_VERDE      2   // LED Verde – saída digital
#define PIN_LED_VERMELHO   4   // LED Vermelho – saída digital
#define PIN_JOY_Y          8   // Joystick Y – ADC1_CH7 (funciona com WiFi)
#define PIN_JOY_SW        21   // Botão joystick – pull-up interno

// ── Limiar de luz ────────────────────────────────────────────
// LDR com divisor 10kΩ: ambiente normal de sala ~1500–3000
// Ajuste se necessário observando o valor no Monitor Serial
#define LIMIAR_LUZ        1500

// ── Joystick: calibração ──────────────────────────────────────
// O centro real do joystick pode variar entre 1800–2200.
// Se o servo se mover sozinho, aumente JOY_ZONA_MORTA.
#define JOY_CENTRO        2792
#define JOY_ZONA_MORTA    700   // ±700 → zona neutra

// ── Posições do servo ────────────────────────────────────────
#define SERVO_FRENTE      135
#define SERVO_TRAS         45
#define SERVO_NEUTRO       90

// ── Intervalos ───────────────────────────────────────────────
#define INTERVALO_MS      2000UL
#define DEBOUNCE_MS        300UL

// ── Objetos ──────────────────────────────────────────────────
DHTesp dht;
Servo  servoMotor;

// ── Estado global ────────────────────────────────────────────
bool roboLigado       = true;
bool alertaEnviado    = false;
bool wifiConectado    = false;
int  posicaoServo     = SERVO_NEUTRO;

unsigned long ultimaLeitura  = 0;
unsigned long ultimoDebounce = 0;

// ============================================================
//  Wi-Fi com timeout
// ============================================================
void conectarWifi() {
  Serial.print(F("[WiFi] Conectando a: "));
  Serial.println(ssid);
  WiFi.begin(ssid, password);

  int tentativas = 0;
  while (WiFi.status() != WL_CONNECTED && tentativas < 30) {
    delay(500);
    Serial.print('.');
    tentativas++;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    wifiConectado = true;
    Serial.print(F("[WiFi] Conectado! IP: "));
    Serial.println(WiFi.localIP());
  } else {
    wifiConectado = false;
    Serial.println(F("[WiFi] FALHA na conexao. Robo opera SEM WhatsApp."));
  }
}

// ============================================================
//  Enviar WhatsApp via CallmeBot
// ============================================================
void enviarWhatsApp(const String& mensagem) {
  if (!wifiConectado || WiFi.status() != WL_CONNECTED) {
    Serial.println(F("[WhatsApp] Sem Wi-Fi - mensagem nao enviada."));
    return;
  }
  String url = "https://api.callmebot.com/whatsapp.php?phone=" + phoneNumber
               + "&apikey=" + apiKey
               + "&text="   + urlEncode(mensagem);
  HTTPClient http;
  http.begin(url);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  int codigo = http.POST(url);
  Serial.print(F("[WhatsApp] HTTP: "));
  Serial.println(codigo);
  http.end();
}

// ============================================================
//  Enviar leitura ao backend Python (Etapa 03)
// ============================================================
void enviarAoBackend(float temp, float umidade, int ldr, bool presenca, int prob) {

  if (!wifiConectado || WiFi.status() != WL_CONNECTED) {
    Serial.println(F("[Supabase] WiFi desconectado."));
    return;
  }

  String json = "{";
  json += "\"temperatura_c\":"      + String(temp, 1) + ",";
  json += "\"umidade_pct\":"        + String(umidade, 1) + ",";
  json += "\"luminosidade\":"       + String(ldr) + ",";
  json += "\"presenca\":"           + String(presenca ? 1 : 0) + ",";
  json += "\"probabilidade_vida\":" + String(prob);
  json += "}";

  HTTPClient http;

  http.begin(BACKEND_URL);

  // Headers obrigatórios Supabase
  http.addHeader("Content-Type", "application/json");
  http.addHeader("apikey", SUPABASE_API_KEY);
  http.addHeader("Authorization", "Bearer " + String(SUPABASE_API_KEY));
  http.addHeader("Prefer", "return=minimal");

  int codigo = http.POST(json);

  Serial.print(F("[Supabase] HTTP Response: "));
  Serial.println(codigo);

  if (codigo > 0) {

    String resposta = http.getString();

    Serial.println(F("[Supabase] Resposta:"));
    Serial.println(resposta);

    if (codigo == 201) {
      Serial.println(F("[Supabase] Dados inseridos com sucesso!"));
    }

  } else {

    Serial.print(F("[Supabase] ERRO HTTP: "));
    Serial.println(http.errorToString(codigo));

  }

  http.end();
}

// ============================================================
//  Controle do servo (só escreve quando muda de posição)
// ============================================================
void setServo(int pos, const __FlashStringHelper* label) {
  if (posicaoServo != pos) {
    servoMotor.write(pos);
    posicaoServo = pos;
    Serial.println(label);
  }
}

void moverFrente() { setServo(SERVO_FRENTE, F("[Servo] FRENTE (135 graus)"));  }
void moverTras()   { setServo(SERVO_TRAS,   F("[Servo] TRAS   (45 graus)"));   }
void pararServo()  { setServo(SERVO_NEUTRO, F("[Servo] NEUTRO (90 graus)"));   }

// ============================================================
//  LEDs
// ============================================================
void ledVerde() {
  digitalWrite(PIN_LED_VERDE,    HIGH);
  digitalWrite(PIN_LED_VERMELHO, LOW);
}
void ledVermelho() {
  digitalWrite(PIN_LED_VERDE,    LOW);
  digitalWrite(PIN_LED_VERMELHO, HIGH);
}

// ============================================================
//  Joystick + controle do servo
//  Chamado a cada iteração do loop — sem delay
// ============================================================
void lerJoystickEControlarServo() {

  // ── Botão: liga/desliga com debounce ──────────────────────
  if (digitalRead(PIN_JOY_SW) == LOW) {
    unsigned long agora = millis();
    if (agora - ultimoDebounce > DEBOUNCE_MS) {
      ultimoDebounce = agora;
      roboLigado    = !roboLigado;
      alertaEnviado = false;
      if (roboLigado) {
        Serial.println(F("[Joystick] Botao → Robo LIGADO"));
        ledVerde();
      } else {
        Serial.println(F("[Joystick] Botao → Robo DESLIGADO"));
        pararServo();
        ledVermelho();
      }
    }
    return;
  }

  // ── Servo parado se robô desligado ────────────────────────
  if (!roboLigado) {
    pararServo();
    return;
  }

  // ── Leitura do eixo Y com média de 3 amostras ─────────────
  int joyY = (analogRead(PIN_JOY_Y) + analogRead(PIN_JOY_Y) + analogRead(PIN_JOY_Y)) / 3;

  if      (joyY > JOY_CENTRO + JOY_ZONA_MORTA) moverFrente();
  else if (joyY < JOY_CENTRO - JOY_ZONA_MORTA) moverTras();
  else                                           pararServo();
}

// ============================================================
//  Cálculo de probabilidade de vida
// ============================================================
int calcularProbabilidade(float temp, float umidade, int ldr, bool presenca) {
  int prob = 0;
  if (temp    >= 15.0f && temp    <= 30.0f) prob += 25;
  if (umidade >= 40.0f && umidade <= 70.0f) prob += 25;
  if (ldr     >  LIMIAR_LUZ)               prob += 20;
  if (presenca)                             prob += 30;
  return prob;
}

// ============================================================
//  Leitura dos sensores e tomada de decisão (a cada 2 s)
// ============================================================
void lerSensoresEAgir() {

  // ── 1. DHT22 ─────────────────────────────────────────────
  TempAndHumidity dados = dht.getTempAndHumidity();
  float temp    = dados.temperature;
  float umidade = dados.humidity;
  if (isnan(temp) || isnan(umidade)) {
    Serial.println(F("[DHT22] Erro de leitura!"));
    temp = 0.0f; umidade = 0.0f;
  }

  // ── 2. LDR – média de 5 leituras ─────────────────────────
  long soma = 0;
  for (int i = 0; i < 5; i++) { soma += analogRead(PIN_LDR); delay(2); }
  int ldrValor = soma / 5;

  // ── 3. PIR ───────────────────────────────────────────────
  // Lê duas vezes com pequeno intervalo para confirmar sinal
  bool leitura1 = (digitalRead(PIN_PIR) == HIGH);
  delay(10);
  bool leitura2 = (digitalRead(PIN_PIR) == HIGH);
  bool presenca = (leitura1 || leitura2);

  // ── 4. Probabilidade ──────────────────────────────────────
  int prob = calcularProbabilidade(temp, umidade, ldrValor, presenca);

  // ── 5. Monitor Serial ─────────────────────────────────────
  Serial.println(F("========================================"));
  Serial.print(F("Temperatura:           ")); Serial.print(temp, 1);    Serial.println(F(" C"));
  Serial.print(F("Umidade:               ")); Serial.print(umidade, 1); Serial.println(F(" %"));
  Serial.print(F("Intensidade da luz:    ")); Serial.println(ldrValor);
  Serial.print(F("Presenca:              "));
  Serial.println(presenca ? F("Presenca detectada") : F("Sem presenca"));
  Serial.print(F("Joystick Y (raw):      ")); Serial.println(analogRead(PIN_JOY_Y));
  Serial.print(F("Estado do robo:        "));
  if      (!roboLigado) Serial.println(F("DESLIGADO"));
  else if (prob > 75)   Serial.println(F("ALERTA"));
  else                  Serial.println(F("LIGADO"));
  Serial.print(F("Probabilidade de vida: ")); Serial.print(prob); Serial.println(F("%"));

  // ── 6. Decisão LED + alerta ───────────────────────────────
  if (!roboLigado) {
    ledVermelho();

  } else if (prob > 75) {
    ledVermelho();
    Serial.println(F(">>> ALERTA! Alta probabilidade de vida detectada!"));
    if (!alertaEnviado) {
      enviarWhatsApp("Alerta! Alta probabilidade de vida detectada no planeta.");
      alertaEnviado = true;
    }

  } else {
    ledVerde();
    Serial.println(F(">>> Exploracao normal. Nenhum indicio relevante detectado."));
    alertaEnviado = false;
  }

  // ── 7. Enviar ao backend (Etapa 03) ──────────────────────
  enviarAoBackend(temp, umidade, ldrValor, presenca, prob);

  Serial.println(F("========================================"));
}

// ============================================================
//  SETUP
// ============================================================
void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println();
  Serial.println(F("╔══════════════════════════════════════╗"));
  Serial.println(F("║  ROBO EXPLORADOR – ESP32-S3-WROOM-1  ║"));
  Serial.println(F("╚══════════════════════════════════════╝"));

  // ── Pinos ────────────────────────────────────────────────
  pinMode(PIN_PIR,          INPUT);
  pinMode(PIN_LED_VERDE,    OUTPUT);
  pinMode(PIN_LED_VERMELHO, OUTPUT);
  pinMode(PIN_JOY_SW,       INPUT_PULLUP);

  digitalWrite(PIN_LED_VERDE,    LOW);
  digitalWrite(PIN_LED_VERMELHO, LOW);

  // ── Teste de LEDs ────────────────────────────────────────
  Serial.println(F("[HW] Testando LEDs..."));
  digitalWrite(PIN_LED_VERDE,    HIGH); delay(400);
  digitalWrite(PIN_LED_VERDE,    LOW);
  digitalWrite(PIN_LED_VERMELHO, HIGH); delay(400);
  digitalWrite(PIN_LED_VERMELHO, LOW);
  delay(200);
  ledVerde(); // estado inicial: robô ligado

  // ── DHT22 ────────────────────────────────────────────────
  Serial.println(F("[HW] Iniciando DHT22..."));
  dht.setup(PIN_DHT, DHTesp::DHT22);
  delay(3000);

  // ── Servo ────────────────────────────────────────────────
  Serial.println(F("[HW] Iniciando servo..."));
  servoMotor.attach(PIN_SERVO);
  servoMotor.write(SERVO_NEUTRO);
  posicaoServo = SERVO_NEUTRO;
  delay(500);

  // ── Diagnóstico inicial ──────────────────────────────────
  Serial.println(F("[HW] Diagnostico inicial:"));
  Serial.print  (F("     Joystick Y (GPIO 8) = ")); Serial.println(analogRead(PIN_JOY_Y));
  Serial.print  (F("     LDR       (GPIO 7)  = ")); Serial.println(analogRead(PIN_LDR));
  Serial.print  (F("     PIR       (GPIO 13) = ")); Serial.println(digitalRead(PIN_PIR));
  Serial.print  (F("     Botao SW  (GPIO 21) = ")); Serial.println(digitalRead(PIN_JOY_SW));
  // Se Joystick Y != ~2048 em repouso, ajuste JOY_CENTRO no topo do código

  // ── Wi-Fi ────────────────────────────────────────────────
  conectarWifi();

  Serial.println(F("[Sistema] Robo pronto!"));
  Serial.println(F("  Botao joystick  → LIGAR / DESLIGAR"));
  Serial.println(F("  Eixo Y joystick → mover servo"));
  Serial.println(F("  Monitor Serial  → LIGAR ou DESLIGAR"));
  Serial.println();
}

// ============================================================
//  LOOP
// ============================================================
void loop() {

  // ── Comandos via Monitor Serial ───────────────────────────
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "DESLIGAR") {
      roboLigado = false;
      pararServo();
      ledVermelho();
      Serial.println(F("[Comando] DESLIGAR recebido."));
    } else if (cmd == "LIGAR") {
      roboLigado    = true;
      alertaEnviado = false;
      ledVerde();
      Serial.println(F("[Comando] LIGAR recebido. Robo reativado."));
    }
  }

  // ── Joystick: lido a cada iteração do loop ────────────────
  lerJoystickEControlarServo();

  // ── Sensores: a cada 2 segundos ───────────────────────────
  unsigned long agora = millis();
  if (agora - ultimaLeitura >= INTERVALO_MS) {
    ultimaLeitura = agora;
    lerSensoresEAgir();
  }
}