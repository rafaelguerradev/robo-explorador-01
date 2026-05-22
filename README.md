# Robô Explorador Espacial – ESP32-S3-WROOM-1
Atividade prática de IOT na Universidade Senai Cimatec
Projeto desenvolvido utilizando o ESP32-S3-WROOM-1 com integração de sensores, atuadores, comunicação Wi-Fi, envio de mensagens via WhatsApp e armazenamento de dados em nuvem utilizando Supabase.

---

# Código da etapa no WOKWI (simulação base do joystick)

https://wokwi.com/projects/463298922543656961

---

# Objetivo

O objetivo deste projeto foi desenvolver um sistema embarcado capaz de:

- Realizar leitura de sensores ambientais;
- Detectar presença através de sensor PIR;
- Controlar um servo motor utilizando joystick;
- Exibir estados do sistema através de LEDs;
- Enviar alertas via WhatsApp;
- Armazenar leituras dos sensores em um banco de dados PostgreSQL utilizando Supabase REST API;
- Simular o circuito utilizando o Wokwi.

O projeto simula um robô explorador espacial responsável por analisar condições ambientais e identificar possíveis indícios de vida em um planeta.

---

# Funcionalidades do Projeto

- ✅ Leitura de temperatura e umidade (DHT22)
- ✅ Leitura de luminosidade (LDR)
- ✅ Detecção de presença (PIR)
- ✅ Controle de servo motor via joystick
- ✅ LEDs indicadores de estado
- ✅ Comunicação Wi-Fi
- ✅ Envio de alerta para WhatsApp
- ✅ Integração com banco de dados Supabase
- ✅ Monitoramento via Serial Monitor
- ✅ Simulação completa no Wokwi

---

# Componentes Utilizados

| Componente | Quantidade |
|---|---|
| ESP32-S3-WROOM-1 | 1 |
| Sensor DHT22 | 1 |
| Sensor PIR | 1 |
| LDR (fotoresistor) | 1 |
| Servo Motor | 1 |
| Joystick Analógico | 1 |
| LED Verde | 1 |
| LED Vermelho | 1 |
| Resistores | 2 |
| Jumpers | Diversos |

---

# Mapeamento dos Pinos

| Componente | GPIO |
|---|---|
| DHT22 | GPIO 16 |
| LDR | GPIO 7 |
| Sensor PIR | GPIO 13 |
| Servo Motor | GPIO 18 |
| LED Verde | GPIO 2 |
| LED Vermelho | GPIO 4 |
| Joystick eixo Y | GPIO 8 |
| Botão do Joystick | GPIO 21 |

---

# Integração com Supabase

O projeto utiliza o Supabase como banco de dados em nuvem para armazenamento das leituras realizadas pelo robô.

## Dados enviados

- Temperatura
- Umidade
- Luminosidade
- Presença
- Probabilidade de vida

## API utilizada

API = "sua_api"

---

# Integração com WhatsApp

O sistema envia alertas automáticos via WhatsApp utilizando a API do CallMeBot quando há alta probabilidade de vida detectada.

---

# Lógica de Probabilidade de Vida

O sistema calcula uma probabilidade baseada nos sensores:

| Condição | Pontuação |
|---|---|
| Temperatura adequada | +25 |
| Umidade adequada | +25 |
| Luminosidade adequada | +20 |
| Presença detectada | +30 |

## Resultado

- Até 75% → Exploração normal
- Acima de 75% → ALERTA de vida detectada

---

# Tecnologias Utilizadas

- Arduino IDE
- ESP32
- C++
- Supabase
- PostgreSQL
- Wokwi
- CallMeBot API

---

# Estrutura Geral do Sistema

```text
Sensores → ESP32 → Wi-Fi → Supabase → PostgreSQL
                     ↓
               WhatsApp Alert
```

---

Projeto desenvolvido para fins acadêmicos no SENAI CIMATEC, utilizando conceitos de sistemas embarcados, IoT e integração com serviços em nuvem.
