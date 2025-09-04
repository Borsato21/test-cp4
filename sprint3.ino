#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>

// Pinos dos dois sensores ultrassônicos
#define TRIG1 5
#define ECHO1 18
#define TRIG2 19
#define ECHO2 21

// LED e Buzzer
#define ALERT_LED_PIN 2
#define BUZZER_PIN 4

// Wi-Fi
const char* ssid = "2.4G_BLITOCOP";  // Troque para sua rede real no ESP32 físico
const char* password = "blito@2021";

// ThingSpeak
const char* apiKey = "VMJC6RB3I8P7UL88";
const char* server = "http://api.thingspeak.com";

// Distância limite (bola na linha)
const int DIST_MAX = 400;

// Servidor Web na porta 80
WebServer webServer(80);

// Variáveis de status
String statusBola = "Aguardando...";
int ultimoSensor = 0; // 1 = direita, 2 = esquerda

void setup() {
  Serial.begin(115200);

  // Pinos sensores
  pinMode(TRIG1, OUTPUT);
  pinMode(ECHO1, INPUT);
  pinMode(TRIG2, OUTPUT);
  pinMode(ECHO2, INPUT);

  // Pinos saída
  pinMode(ALERT_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(ALERT_LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  // Conexão Wi-Fi
  WiFi.begin(ssid, password);
  Serial.print("Conectando ao WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(" conectado!");
  Serial.print("IP do servidor: ");
  Serial.println(WiFi.localIP());

  // Página web estilizada
  webServer.on("/", []() {
    String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>";
    html += "<meta http-equiv='refresh' content='2'>";
    html += "<title>Passa a Bola - Painel</title>";
    html += "<style>";
    html += "body { background-color:#1e1e1e; color:white; font-family: Arial, sans-serif; text-align:center; }";
    html += ".status { font-size:3em; padding:50px; margin-top:100px; border-radius:20px; display:inline-block; animation: blink 1s infinite; }";
    html += "@keyframes blink { 50% { opacity: 0.5; } }";
    html += "</style>";
    html += "</head><body>";
    html += "<h1>Passa a Bola ⚽ - Painel de Linha</h1>";

    if (statusBola == "Saiu") {
        html += "<div class='status' style='background-color:red;'>🚨 BOLA SAIU!</div>";
    } else if (statusBola == "Não saiu") {
        html += "<div class='status' style='background-color:green;'>✅ BOLA NÃO SAIU!</div>";
    } else {
        html += "<div class='status' style='background-color:gray;'>⏳ Aguardando...</div>";
    }

    html += "</body></html>";
    webServer.send(200, "text/html", html);
  });

  webServer.begin();
}

long medirDistancia(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long duracao = pulseIn(echoPin, HIGH, 30000); // timeout 30ms
  long distancia = (duracao / 2) * 0.0344;
  if (distancia == 0 || distancia > 500) return 9999; // nada detectado
  return distancia;
}

void loop() {
  webServer.handleClient();

  long dist1 = medirDistancia(TRIG1, ECHO1);
  long dist2 = medirDistancia(TRIG2, ECHO2);

  Serial.print("Sensor 1 (Direita): ");
  Serial.print(dist1);
  Serial.print(" cm | Sensor 2 (Esquerda): ");
  Serial.print(dist2);
  Serial.println(" cm");

  // Atualiza último sensor que detectou a bola
  if (dist1 < DIST_MAX) ultimoSensor = 1; // Direita
  if (dist2 < DIST_MAX) ultimoSensor = 2; // Esquerda

  // Se ambos sensores detectam a bola, define status conforme último sensor
  if (dist1 < DIST_MAX && dist2 < DIST_MAX) {
    if (ultimoSensor == 1) {
      statusBola = "Não saiu";
    } else if (ultimoSensor == 2) {
      statusBola = "Saiu";
    }
    digitalWrite(ALERT_LED_PIN, HIGH);
    tone(BUZZER_PIN, 1000);
  } else {
    digitalWrite(ALERT_LED_PIN, LOW);
    noTone(BUZZER_PIN);
    statusBola = "Aguardando...";
  }

  // Envia dados ao ThingSpeak
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    String url = String(server) + "/update?api_key=" + apiKey +
                 "&field1=" + String(dist1) +
                 "&field2=" + String(dist2) +
                 "&field3=" + String((statusBola == "Saiu") ? 1 : 0);
    http.begin(url);
    int httpCode = http.GET();
    if (httpCode > 0) Serial.println("Dados enviados ao ThingSpeak.");
    else Serial.print("Erro ThingSpeak: "), Serial.println(httpCode);
    http.end();
  } else {
    Serial.println("WiFi não conectado. Tentando reconectar...");
    WiFi.reconnect();
  }

  delay(1000);
}

