#include <WiFi.h>
#include <PubSubClient.h>
#include "DHT.h"

// =========================================================================
// 1. MAPEAMENTO DE PINOS E DEFINIÇÕES
// =========================================================================
#define PINO_DHT    15 
#define PINO_BOTAO  4
#define PINO_R      18
#define PINO_G      19
#define PINO_B      21
#define PINO_POT    1
#define PINO_LDR    2
#define PINO_BUZZER 23

#define MODELO_DHT DHT22 
DHT dht(PINO_DHT, MODELO_DHT);

// =========================================================================
// 2. CONFIGURAÇÕES DE REDE E MQTT
// =========================================================================
const char* WIFI_SSID   = "iPhone de Rafael";
const char* WIFI_PASS   = "roquinfeira";
const char* MQTT_SERVER = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;
const char* CLIENT_ID   = "ESP32S3_Lampada_Pratica_12345"; 

const char* TOPICO_ENVIO    = "senai/cimatec/lampada/sensores";
const char* TOPICO_RECEBIDO = "senai/cimatec/lampada/comandos";

WiFiClient espClient;
PubSubClient client(espClient);

// =========================================================================
// 3. VARIÁVEIS DE CONTROLE GERAL
// =========================================================================
const int LIMITE_LUZ = 2700; 
bool ambienteEscuro = false;
float temperaturaAtual = 20.0;
float umidadeAtual = 50.0;
bool temperaturaSegura = true;

// Temporizadores (millis) para substituir os delays
unsigned long ultimaLeituraDHT = 0;
unsigned long ultimoEnvioMQTT = 0;

// Variáveis da Interrupção do Botão
volatile bool sistemaAtivo = true; 
volatile unsigned long ultimoAcionamento = 0;
const unsigned long TEMPO_DEBOUNCE = 250; 

// Variáveis para Comando Remoto via Nuvem
bool modoRemotoAtivo = false;
String corRemota = "";

// =========================================================================
// 4. INTERRUPÇÃO EXTERNA DO BOTÃO
// =========================================================================
void IRAM_ATTR trataInterrupcaoBotao() {
  unsigned long tempoAtual = millis();
  if ((tempoAtual - ultimoAcionamento) > TEMPO_DEBOUNCE) {
    sistemaAtivo = !sistemaAtivo; 
    ultimoAcionamento = tempoAtual;
  }
}

// =========================================================================
// 5. FUNÇÕES AUXILIARES DE ATUADORES
// =========================================================================
void functionLED_APAGAR() {
  digitalWrite(PINO_R, LOW);
  digitalWrite(PINO_G, LOW);
  digitalWrite(PINO_B, LOW);
}

// =========================================================================
// 6. FUNÇÃO DO DHT22 + BUZZER
// =========================================================================
void functionDHT() {
  // Executa apenas a cada 2 segundos sem bloquear o resto do programa
  if (millis() - ultimaLeituraDHT < 2000) return;
  ultimaLeituraDHT = millis();

  float u = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(u) || isnan(t)) {
    Serial.println("Erro: Falha ao ler os dados do DHT22!");
    return; 
  }

  umidadeAtual = u;
  temperaturaAtual = t;
  
  Serial.print("\nUmidade: "); Serial.print(umidadeAtual); Serial.print(" %  |  ");
  Serial.print("Temperatura: "); Serial.print(temperaturaAtual); Serial.println(" °C");

  // Alerta de segurança: aciona o buzzer se estiver fora da faixa 0°C a 25°C
  if (temperaturaAtual < 0.0 || temperaturaAtual > 27.0) {
    temperaturaSegura = false;
    Serial.println(">>> PERIGO! Temperatura fora da faixa segura <<<");
    if (sistemaAtivo) digitalWrite(PINO_BUZZER, HIGH);
  } else {
    temperaturaSegura = true;
    digitalWrite(PINO_BUZZER, LOW);
  }
}

// =========================================================================
// 7. FUNÇÃO DO LDR
// =========================================================================
bool functionLDR() {
  int leituraLDR = analogRead(PINO_LDR);
  
  if (leituraLDR < LIMITE_LUZ) {
    ambienteEscuro = false;
  } else {
    ambienteEscuro = true;
  }
  return ambienteEscuro;
}

// =========================================================================
// 8. FUNÇÃO DO POTENCIÔMETRO (Controle de Cores)
// =========================================================================
void functionPOT() {
  int leitura = analogRead(PINO_POT);
  float tensao = (leitura / 4095.0) * 3.3;

  Serial.print("Potenciômetro: "); Serial.print(leitura);
  Serial.print(" ("); Serial.print(tensao); Serial.print(" V) -> Cor: ");

  if (leitura < 682) {
    Serial.println("VERMELHO");
    digitalWrite(PINO_R, HIGH); digitalWrite(PINO_G, LOW); digitalWrite(PINO_B, LOW);
  } else if (leitura < 1365) {
    Serial.println("AMARELO");
    digitalWrite(PINO_R, HIGH); digitalWrite(PINO_G, HIGH); digitalWrite(PINO_B, LOW);
  } else if (leitura < 2047) {
    Serial.println("BRANCO");
    digitalWrite(PINO_R, HIGH); digitalWrite(PINO_G, HIGH); digitalWrite(PINO_B, HIGH);
  } else if (leitura < 2730) {
    Serial.println("AZUL TURQUESA");
    digitalWrite(PINO_R, LOW); digitalWrite(PINO_G, HIGH); digitalWrite(PINO_B, HIGH);
  } else if (leitura < 3412) {
    Serial.println("AZUL");
    digitalWrite(PINO_R, LOW); digitalWrite(PINO_G, LOW); digitalWrite(PINO_B, HIGH);
  } else {
    Serial.println("ROXO");
    digitalWrite(PINO_R, HIGH); digitalWrite(PINO_G, LOW); digitalWrite(PINO_B, HIGH);
  }
}

// =========================================================================
// 9. FUNÇÕES DE REDE (WI-FI E MQTT)
// =========================================================================
void functionWIFI() {
  Serial.print("[WI-FI] Conectando a: "); Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\n[WI-FI] Conectado com sucesso!");
}

void functionMQTT_CONECTAR() {
  while (!client.connected()) {
    Serial.print("[MQTT] Conectando ao Broker... ");
    if (client.connect(CLIENT_ID)) {
      Serial.println("CONECTADO!");
      client.subscribe(TOPICO_RECEBIDO);
    } else {
      Serial.print("Falha. Erro: "); Serial.print(client.state());
      Serial.println(" -> Retentando em 5 segundos...");
      delay(5000);
    }
  }
}

void functionMQTT_ENVIAR() {
  // Publica telemetria na internet apenas a cada 5 segundos
  if (millis() - ultimoEnvioMQTT < 5000) return;
  ultimoEnvioMQTT = millis();

  String payload = "Temp: " + String(temperaturaAtual, 1) + " C" +
                   " | Umid: " + String(umidadeAtual, 0) + " %" +
                   " | Luz: " + (ambienteEscuro ? String("ESCURO") : String("CLARO")) +
                   " | Status: " + (sistemaAtivo ? String("ATIVO") : String("DESATIVADO"));

  Serial.print("[MQTT] Publicando -> "); Serial.println(payload);
  client.publish(TOPICO_ENVIO, payload.c_str());
}

void retornoMQTT(char* topic, byte* payload, unsigned int length) {
  String mensagem = "";
  for (int i = 0; i < length; i++) mensagem += (char)payload[i];
  
  Serial.print("\n[MQTT COMANDO]: "); Serial.println(mensagem);

  if (mensagem == "LIGAR") {
    sistemaAtivo = true;
    modoRemotoAtivo = false;
  } else if (mensagem == "DESLIGAR") {
    sistemaAtivo = false;
  } else if (mensagem == "VERMELHO" || mensagem == "AMARELO" || mensagem == "AZUL") {
    modoRemotoAtivo = true;
    corRemota = mensagem;
  } else if (mensagem == "LOCAL") {
    modoRemotoAtivo = false;
  }
}

// =========================================================================
// 10. SETUP
// =========================================================================
void setup() {
  Serial.begin(115200);
  unsigned long tempoInicio = millis();
  while (!Serial && (millis() - tempoInicio < 5000)) { delay(10); }

  Serial.println("\n==============================================");
  Serial.println("--- SISTEMA MODULAR LÂMPADA INTELIGENTE ---");
  Serial.println("==============================================");

  dht.begin();
  pinMode(PINO_R, OUTPUT); pinMode(PINO_G, OUTPUT); pinMode(PINO_B, OUTPUT);
  pinMode(PINO_BUZZER, OUTPUT);
  pinMode(PINO_POT, INPUT); pinMode(PINO_LDR, INPUT);
  
  pinMode(PINO_BOTAO, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PINO_BOTAO), trataInterrupcaoBotao, FALLING);

  functionWIFI();
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(retornoMQTT);
}

// =========================================================================
// 11. LOOP PRINCIPAL (Limpo e Organizado)
// =========================================================================
void loop() {
  // 1. Manutenção da conexão com a nuvem
  if (!client.connected()) functionMQTT_CONECTAR();
  client.loop();

  // 2. Leitura modular dos sensores
  functionDHT();
  bool escuro = functionLDR();

  // 3. Controle inteligente de acionamento
  if (!sistemaAtivo || !temperaturaSegura || !escuro) {
    functionLED_APAGAR();
    if (!sistemaAtivo) digitalWrite(PINO_BUZZER, LOW);
  } else {
    // Se estiver em modo remoto obedece a nuvem; senão, obedece o potenciômetro
    if (modoRemotoAtivo) {
      if (corRemota == "VERMELHO")      { digitalWrite(PINO_R, HIGH); digitalWrite(PINO_G, LOW);  digitalWrite(PINO_B, LOW); }
      else if (corRemota == "AMARELO")  { digitalWrite(PINO_R, HIGH); digitalWrite(PINO_G, HIGH); digitalWrite(PINO_B, LOW); }
      else if (corRemota == "AZUL")     { digitalWrite(PINO_R, LOW);  digitalWrite(PINO_G, LOW);  digitalWrite(PINO_B, HIGH); }
    } else {
      functionPOT();
      delay(800);
    }
  }

  // 4. Envio periódico de dados para o broker MQTT
  functionMQTT_ENVIAR();
}