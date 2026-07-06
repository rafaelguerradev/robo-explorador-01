// =========================================================================
// 1. MAPEAMENTO DOS PINOS
// =========================================================================
#include "DHT.h"
#include <WiFi.h>
#include <PubSubClient.h>

#define PINO_DHT 15
#define PINO_BOTAO 1
#define PINO_POT 16
#define PINO_R 17
#define PINO_G 18
#define PINO_B 21

const char* WIFI_SSID = "iPhone de Rafael";
const char* WIFI_PASS = "roquinfeira";

// Servidor Broker MQTT Público e Gratuito para testes
const char* MQTT_SERVER = "broker.hivemq.com";
const int   MQTT_PORT   = 1883; // Porta padrão MQTT (sem criptografia SSL)

// ID único para o seu ESP32 no servidor (Se dois dispositivos usarem o mesmo ID, eles brigam!)
const char* CLIENT_ID   = "ESP32S3_Lampada_Pratica_12345"; 

// Tópicos que vamos utilizar
const char* TOPICO_ENVIO    = "senai/cimatec/lampada/sensores"; // Para publicar dados
const char* TOPICO_RECEBIDO = "senai/cimatec/lampada/comandos"; // Para receber ordens

WiFiClient espClient;           // Cria o cliente de rede Wi-Fi
PubSubClient client(espClient); // Cria o cliente MQTT utilizando a rede Wi-Fi

unsigned long ultimoEnvio = 0;

// --- VARIÁVEIS DA INTERRUPÇÃO EXTERNA (OBRIGATÓRIO SER VOLATILE) ---
volatile bool sistemaAtivo = true; // Controla se o sistema está LIGADO (true) ou DESLIGADO (false)
volatile unsigned long ultimoAcionamento = 0;
const unsigned long TEMPO_DEBOUNCE = 250; // 250 milissegundos para evitar "quique" mecânico

// Define qual é o modelo do sensor utilizado (DHT22 ou DHT11)
#define MODELO_DHT DHT22 

// Cria o objeto 'dht' passando o pino e o modelo como parâmetros
DHT dht(PINO_DHT, MODELO_DHT);


void retornoMQTT(char* topic, byte* payload, unsigned int length) {
  Serial.print("\n[MQTT] Mensagem recebida no tópico: ");
  Serial.println(topic);

  // Converte o payload (vetor de bytes) em uma String legível
  String mensagem = "";
  for (int i = 0; i < length; i++) {
    mensagem += (char)payload[i];
  }
  
  Serial.print("Conteúdo da mensagem: ");
  Serial.println(mensagem);

  // --- LÓGICA DE CONTROLE REMOTO ---
  // Exemplo: Se receber a palavra "LIGAR", acende o LED interno da placa
  if (mensagem == "LIGAR") {
    Serial.println(" -> Comando aceito: LIGANDO SISTEMA!");
    sistemaAtivo = true;
  } 
  else if (mensagem == "DESLIGAR") {
    Serial.println(" -> Comando aceito: DESLIGANDO SISTEMA!");
    sistemaAtivo = false;
    
    // Apaga os LEDs imediatamente ao receber o comando de desligar
    digitalWrite(PINO_R, LOW);
    digitalWrite(PINO_G, LOW);
    digitalWrite(PINO_B, LOW);
  }
}

// =========================================================================
// 4. CONEXÃO COM O WI-FI
// =========================================================================
void conectarWiFi() {
  Serial.print("\n[WI-FI] Conectando à rede: ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA); // Configura o ESP32 no modo Estação (se conecta a um roteador)
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  // Fica em loop esperando a conexão ser estabelecida
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n[WI-FI] Conectado com sucesso!");
  Serial.print("Endereço IP atribuído: ");
  Serial.println(WiFi.localIP());
}

// =========================================================================
// 5. CONEXÃO E RECONEXÃO COM O BROKER MQTT
// =========================================================================
void reconectarMQTT() {
  // Enquanto não estiver conectado ao Broker MQTT...
  while (!client.connected()) {
    Serial.print("[MQTT] Tentando conectar ao Broker... ");
    
    // Tenta conectar passando o CLIENT_ID
    if (client.connect(CLIENT_ID)) {
      Serial.println("CONECTADO!");
      
      // IMPORTANTE: Assim que conecta, ASSINA (Subscribe) o tópico de comandos!
      client.subscribe(TOPICO_RECEBIDO);
      Serial.print("[MQTT] Assinado no tópico de escuta: ");
      Serial.println(TOPICO_RECEBIDO);
      
    } else {
      Serial.print("Falha na conexão. Erro código: ");
      Serial.print(client.state());
      Serial.println(" -> Tentando novamente em 5 segundos...");
      delay(5000);
    }
  }
}

// =========================================================================
// ROTINA DE INTERRUPÇÃO EXTERNA (ISR)
// Executada instantaneamente quando o botão é pressionado (Borda de Descida / FALLING)
// =========================================================================
void IRAM_ATTR trataInterrupcaoBotao() {
  unsigned long tempoAtual = millis();
  
  // Filtro de Debounce: Só aceita o clique se passou o tempo mínimo desde a última ativação
  if ((tempoAtual - ultimoAcionamento) > TEMPO_DEBOUNCE) {
    sistemaAtivo = !sistemaAtivo; // Inverte o estado atual do sistema (Toggle)
    ultimoAcionamento = tempoAtual;
  }
}


float fun_dht(){
  delay(2000);
  // Lê a umidade relativa do ar em porcentagem (%)
  float umidade = dht.readHumidity();
  // Lê a temperatura em graus Celsius (°C)
  float temperatura = dht.readTemperature();

  // Verifica se houve alguma falha na leitura (isnan = "Is Not a Number")
  // Se o fio estiver solto ou ligado errado, o sensor retorna NaN e entramos aqui:
  if (isnan(umidade) || isnan(temperatura)) {
    Serial.println("Erro: Falha ao ler os dados do DHT22! Verifique a fiação.");
    return 0; // Interrompe essa volta do loop e tenta de novo em 2 segundos
  }

  // Exibe os dados formatados no Monitor Serial
  Serial.print("Umidade: ");
  Serial.print(umidade);
  Serial.print(" %  |  ");
  
  Serial.print("Temperatura: ");
  Serial.print(temperatura);
  Serial.println(" °C");

  if (temperatura > 27 || temperatura < 0){
    Serial.println("CUIDADO! CIRCUITO COM TEMPERATURA FORA DO LIMITE");
  }

  return temperatura;
}

int functionPOT(){
  // Lê o valor analógico de 0 a 4095
  int leitura = analogRead(PINO_POT);

  // Converte a leitura em uma escala de tensão real (de 0.0V até 3.3V)
  float tensao = (leitura / 4095.0) * 3.3;

  Serial.print("Potenciômetro: ");
  Serial.print(leitura);
  Serial.print(" (");
  Serial.print(tensao);
  Serial.print(" V) -> Cor: ");

  // Lógica de controle de cor baseada no Edital:
  if (leitura < 682) {
    Serial.println("VERMELHO");
    digitalWrite(PINO_R, HIGH);
    digitalWrite(PINO_G, LOW);
    digitalWrite(PINO_B, LOW);
    
  } else if (leitura < 1365) {
    Serial.println("AMARELO");
    digitalWrite(PINO_R, HIGH);
    digitalWrite(PINO_G, HIGH);
    digitalWrite(PINO_B, LOW);
    
  } else if (leitura < 2047) {
    Serial.println("BRANCO");
    digitalWrite(PINO_R, HIGH);
    digitalWrite(PINO_G, HIGH);
    digitalWrite(PINO_B, HIGH);
  
  } else if (leitura < 2730) {
    Serial.println("AZUL TURQUESA");
    digitalWrite(PINO_R, LOW);
    digitalWrite(PINO_G, HIGH);
    digitalWrite(PINO_B, HIGH);
  
  } else if (leitura < 3412) {
    Serial.println("AZUL");
    digitalWrite(PINO_R, LOW);
    digitalWrite(PINO_G, LOW);
    digitalWrite(PINO_B, HIGH);
  
  } else {
    Serial.println("ROXO");
    digitalWrite(PINO_R, HIGH);
    digitalWrite(PINO_G, LOW);
    digitalWrite(PINO_B, HIGH);
  }

  return leitura;
}


void setup() {

  Serial.begin(115200);
  dht.begin();
  pinMode(PINO_BOTAO, INPUT_PULLUP); 
  pinMode(PINO_R, OUTPUT);
  pinMode(PINO_G, OUTPUT);
  pinMode(PINO_B, OUTPUT);
  pinMode(PINO_POT, OUTPUT);

  // --- A MÁGICA DA INTERRUPÇÃO ACONTECE AQUI ---
  // Avisa o hardware: "Se o pino do botão cair para LOW (FALLING), execute trataInterrupcaoBotao na hora!"
  attachInterrupt(digitalPinToInterrupt(PINO_BOTAO), trataInterrupcaoBotao, FALLING);

  conectarWiFi();
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(retornoMQTT);

  Serial.println("--- TESTE PROVA ---");
}

void loop() {
  if (!client.connected()) {
    reconectarMQTT();
  }
  client.loop();

  if (sistemaAtivo) {
    fun_dht(); // Se estiver ativo, lê o sensor normalmente
    functionPOT();
  } else {
    delay(1000);
    Serial.println("[CIRCUITO INTERROMPIDO PELO BOTÃO]"); // Se foi desativado, fica pausado
  }

  unsigned long tempoAtual = millis();
  if (tempoAtual - ultimoEnvio > 5000) {
    ultimoEnvio = tempoAtual;

    String payload = "Temp: " + String(fun_dht()) + " C" +
                   " | Luz: " + String(functionPOT()) + " - Valor do Potenciômetro" +
                   " | Status: " + (sistemaAtivo ? String("ATIVO") : String("DESATIVADO"));
    // Cria uma string simulando um dado de sensor
    String mensagemEnvio = payload;
    
    Serial.print("\n[MQTT] Publicando no tópico: ");
    Serial.println(TOPICO_ENVIO);
    Serial.print("Conteúdo: ");
    Serial.println(mensagemEnvio);

    // Envia a mensagem para o servidor! (Converte a String para vetor de caracteres com .c_str())
    client.publish(TOPICO_ENVIO, mensagemEnvio.c_str());
  }
}