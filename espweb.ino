#include <WiFi.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <LiquidCrystal.h>
#include <DHT.h>

// --- CONFIG WIFI ---
const char* ssid = "NOME_DA_REDE";
const char* password = "SENHA_DA_REDE";

// --- CONFIG WEBSOCKET ---
WebSocketsClient ws;

// === SENSOR ===
DHT dht(21, DHT11);

// --- PINOS ---
const int pinoPot = 34;
const int pinoBotao = 27;
const int pinoLuzLCD = 26;

const int rs = 4, en = 13, d4 = 5, d5 = 18, d6 = 19, d7 = 23;
LiquidCrystal lcd(rs, en, d4, d5, d6, d7);

// --- VARIAVEIS ---
unsigned long ultimoDHT = 0;
unsigned long ultimoEnvio = 0;
int temp = 0;
int pot = 0;

bool sistemaLigado = false;
int ultimoEstadoBotao = HIGH;

// --- CALLBACK DO WEBSOCKET ---
void onWsEvent(WStype_t type, uint8_t * payload, size_t length) {
  switch(type) {
    case WStype_CONNECTED:
      Serial.println("ESP conectado ao servidor WebSocket!");
      break;

    case WStype_DISCONNECTED:
      Serial.println("WebSocket desconectado!");
      break;

    case WStype_TEXT:
      Serial.printf("Mensagem recebida: %s\n", payload);
      break;
  }
}

void setup() {
  Serial.begin(115200);
  dht.begin();
  lcd.begin(16, 2);

  pinMode(pinoBotao, INPUT_PULLUP);
  pinMode(pinoLuzLCD, OUTPUT);

  digitalWrite(pinoLuzLCD, LOW);

  // ======= WIFI =======
  Serial.println("Conectando ao WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(300);
  }

  Serial.println("\nWiFi Conectado!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  // ======= WEBSOCKET =======
  ws.begin("192.168.1.9", 3001, "/");  
  ws.onEvent(onWsEvent);
  ws.setReconnectInterval(2000);

  Serial.println("WebSocket - Tentando conectar...");
}

void loop() {

  ws.loop();   // Mantém WebSocket vivo

  // ======= BOTÃO =======
  int estadoBotao = digitalRead(pinoBotao);
  if (estadoBotao == LOW && ultimoEstadoBotao == HIGH) {
    sistemaLigado = !sistemaLigado;
    delay(200);

    if (sistemaLigado) {
      digitalWrite(pinoLuzLCD, HIGH);
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("SISTEMA ON");
    } else {
      digitalWrite(pinoLuzLCD, LOW);
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("OFF");
    }
  }
  ultimoEstadoBotao = estadoBotao;

  if (!sistemaLigado) return;

  // ======= LEITURA DO SENSOR =======
  if (millis() - ultimoDHT >= 1500) {
    temp = dht.readTemperature();
    ultimoDHT = millis();
    if (isnan(temp)) temp = 0;
  }

  // ======= POT =======
  int leituraPot = analogRead(pinoPot);
  pot = map(leituraPot, 0, 4095, 0, 10);
  pot = constrain(pot, 0, 10);

  // ======= DISPLAY =======
  lcd.setCursor(0, 0);
  lcd.print("TEMP:");
  lcd.setCursor(6, 0);
  lcd.print(temp);

  lcd.setCursor(0, 1);
  lcd.print("POT:");
  lcd.setCursor(5, 1);
  lcd.print(pot);

  // ======= ENVIO PARA O SERVER =======
  if (millis() - ultimoEnvio >= 300) {
    StaticJsonDocument<200> doc;
    doc["temp"] = temp;
    doc["pot"] = pot;

    char buffer[100];
    serializeJson(doc, buffer);

    ws.sendTXT(buffer);

    Serial.print("Enviado: ");
    Serial.println(buffer);

    ultimoEnvio = millis();
  }
}
