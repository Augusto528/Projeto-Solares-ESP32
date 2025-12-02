#include <WiFi.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <LiquidCrystal.h>
#include <DHT.h>

// --- CUSTOM CHARS ---
byte blockChar[8] = {
  B11111,
  B11111,
  B11111,
  B11111,
  B11111,
  B11111,
  B11111,
  B11111
};

int pot_antigo = -999; 
float temp_antigo = -999.0;
unsigned long ultimoTempoDisplay = 0;

// --- CONFIG WIFI ---
const char* ssid = "Gutim";
const char* password = "Gutim0106";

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
  lcd.createChar(0, blockChar);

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
  ws.begin("10.83.89.137", 3001, "/");  
  ws.onEvent(onWsEvent);
  ws.setReconnectInterval(2000);

  Serial.println("WebSocket - Tentando conectar...");
}

void loop() {

  ws.loop();

  // ======= BOTÃO =======
  int estadoBotao = digitalRead(pinoBotao);
  if (estadoBotao == LOW && ultimoEstadoBotao == HIGH) {
    sistemaLigado = !sistemaLigado;
    delay(50);

    if (sistemaLigado) {
      // === LIGANDO ===
      digitalWrite(pinoLuzLCD, HIGH);
      lcd.clear();

      lcd.setCursor(3, 0);
      lcd.print("INICIANDO");

      lcd.setCursor(0, 1);
      for (int i = 0; i < 16; i++) {
        lcd.write(byte(0));
        delay(50);
      }

      delay(200);
      lcd.clear();

      // === LAYOUT PRINCIPAL ===
      lcd.setCursor(1, 0);
      lcd.print("TEMP");

      lcd.setCursor(7, 0);
      lcd.write(byte(0));
      lcd.setCursor(7, 1);
      lcd.write(byte(0));

      lcd.setCursor(10, 0);
      lcd.print("MOTOR");

      temp_antigo = -999;
      pot_antigo = -999;

    } else {
      // === DESLIGANDO ===
      lcd.clear();
      lcd.setCursor(4, 0);
      lcd.print("SISTEMA");
      lcd.setCursor(4, 1);
      lcd.print("OFFLINE");
      delay(1000);

      lcd.noDisplay();
      digitalWrite(pinoLuzLCD, LOW);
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
  if (millis() - ultimoTempoDisplay > 350) {

      // Atualiza TEMP (com 1 casa decimal)
      if (abs(temp - temp_antigo) > 0.2 || temp_antigo == -999) {
          lcd.setCursor(1, 1);
          lcd.print(temp);
          lcd.print(" ");
          temp_antigo = temp;
      }

      // Atualiza MOTOR (potenciômetro 0–10 com 2 dígitos)
      if (pot != pot_antigo) {
          lcd.setCursor(11, 1);
          if (pot < 10) lcd.print("0");
          lcd.print(pot);
          pot_antigo = pot;
      }

      ultimoTempoDisplay = millis();
  }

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
