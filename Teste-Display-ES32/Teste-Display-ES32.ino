#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include "time.h"

// =====================================================
// DISPLAY
// =====================================================
TFT_eSPI tft = TFT_eSPI();

// =====================================================
// WIFI
// =====================================================
const char* ssid = "xxx";
const char* password = "xxx";

// =====================================================
// OPEN WEATHER
// =====================================================
String apiKey = "72f9cbdcd7ee51a9cfdfbcf54c49b91e";

// Cidade fixa
String cidade = "Colatina,ES";

// =====================================================
// NTP
// =====================================================
const char* ntpServer = "pool.ntp.org";

const long gmtOffset_sec = -3 * 3600;
const int daylightOffset_sec = 0;
#define WIFI_TIMEOUT_MS 20000

// =====================================================
// VARIÁVEIS
// =====================================================
String temperatura = "--";
String clima = "--";

unsigned long ultimoClima = 0;

// =====================================================
// CORES
// =====================================================
#define FUNDO TFT_BLACK
#define HEADER TFT_RED
#define TEXTO TFT_GREEN
#define DETALHE TFT_CYAN

// =====================================================
// SETUP
// =====================================================
void setup() {

  Serial.begin(115200);

  // BACKLIGHT
  pinMode(21, OUTPUT);
  digitalWrite(21, HIGH);

  // DISPLAY
  tft.init();

  // Caso fique invertido troque para 3
  tft.setRotation(1);

  tft.fillScreen(FUNDO);

  desenharInterface();

  conectarWiFi();

  // SINCRONIZA RELÓGIO
  configTime(
    gmtOffset_sec,
    daylightOffset_sec,
    ntpServer
  );

  // PRIMEIRA CONSULTA
  atualizarClima();
}

// =====================================================
// LOOP
// =====================================================
void loop() {

  atualizarRelogio();

  // Atualiza clima a cada 10 minutos
  if (millis() - ultimoClima > 600000) {

    ultimoClima = millis();

    atualizarClima();
  }

  delay(1000);
}

// =====================================================
// INTERFACE
// =====================================================
void desenharInterface() {

  tft.fillScreen(FUNDO);

  // Moldura externa
  tft.drawRect(0, 0, 320, 240, TFT_DARKGREY);

  // =====================================================
  // HEADER
  // =====================================================
  tft.fillRoundRect(10, 10, 300, 40, 5, HEADER);

  tft.drawRoundRect(10, 10, 300, 40, 5, TFT_WHITE);

  tft.setTextDatum(MC_DATUM);

  tft.setTextColor(TFT_WHITE, HEADER);

  tft.setTextSize(2);

  tft.drawString("CYD WEATHER CLOCK", 160, 30);

  // =====================================================
  // ÁREA CENTRAL
  // =====================================================
  tft.drawRoundRect(20, 60, 280, 110, 6, DETALHE);

  tft.drawFastHLine(30, 85, 260, TFT_DARKGREY);

  tft.drawFastHLine(30, 155, 260, TFT_DARKGREY);

  tft.setTextColor(TFT_GREEN, FUNDO);

  tft.setTextSize(1);

  tft.drawString("COLATINA - ES", 160, 75);

  // =====================================================
  // RODAPÉ
  // =====================================================
  tft.fillRoundRect(10, 190, 300, 40, 5, TFT_NAVY);

  tft.drawRoundRect(10, 190, 300, 40, 5, TFT_WHITE);

  tft.setTextColor(TFT_WHITE, TFT_NAVY);

  tft.drawString("ESP32 ONLINE", 160, 220);
}

// =====================================================
// WIFI
// =====================================================
void conectarWiFi() {

  tft.setTextColor(TFT_YELLOW, FUNDO);
  tft.setTextSize(1);
  tft.drawString("Conectando WiFi...", 160, 210);

  WiFi.begin(ssid, password);

  unsigned long startAttemptTime = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < WIFI_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.println("WiFi conectado!");

    tft.fillRect(40, 200, 240, 20, TFT_NAVY);
    tft.setTextColor(TFT_GREEN, TFT_NAVY);
    tft.drawString("WiFi conectado", 160, 210);
  } else {
    Serial.println();
    Serial.println("Falha ao conectar WiFi");

    tft.fillRect(40, 200, 240, 20, TFT_NAVY);
    tft.setTextColor(TFT_RED, TFT_NAVY);
    tft.drawString("Falha WiFi", 160, 210);
  }
}

// =====================================================
// RELÓGIO
// =====================================================
void atualizarRelogio() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo)) {

    Serial.println("Erro ao obter hora");

    return;
  }

  // =====================================================
  // HORA
  // =====================================================
  char hora[10];

  strftime(
    hora,
    sizeof(hora),
    "%H:%M:%S",
    &timeinfo
  );

  tft.fillRect(40, 95, 240, 40, FUNDO);

  tft.setTextColor(TEXTO, FUNDO);

  tft.setTextDatum(MC_DATUM);

  tft.setTextSize(4);

  tft.drawString(hora, 160, 115);

  // =====================================================
  // DATA
  // =====================================================
  char data[20];

  strftime(
    data,
    sizeof(data),
    "%d/%m/%Y",
    &timeinfo
  );

  tft.fillRect(60, 140, 200, 20, FUNDO);

  tft.setTextColor(TFT_WHITE, FUNDO);

  tft.setTextSize(2);

  tft.drawString(data, 160, 150);
}

// =====================================================
// CLIMA
// =====================================================
void atualizarClima() {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("WiFi desconectado");

    return;
  }

  WiFiClientSecure client;

  client.setInsecure();

  HTTPClient https;

  String url =
    "https://api.openweathermap.org/data/2.5/weather?q=" +
    cidade +
    "&units=metric&lang=pt_br&appid=" +
    apiKey;

  Serial.println(url);

  if (https.begin(client, url)) {

    int httpCode = https.GET();

    Serial.print("HTTP CODE: ");
    Serial.println(httpCode);

    if (httpCode > 0) {

      String payload = https.getString();

      Serial.println(payload);

      DynamicJsonDocument doc(4096);

      DeserializationError error =
        deserializeJson(doc, payload);

      if (!error) {

        // =====================================================
        // TEMPERATURA
        // =====================================================
        float temp = doc["main"]["temp"];

        temperatura =
          String(temp, 1) + " C";

        // =====================================================
        // CLIMA
        // =====================================================
        clima =
          String((const char*)doc["weather"][0]["description"]);

        Serial.println(temperatura);
        Serial.println(clima);

        // =====================================================
        // TEMPERATURA NA TELA
        // =====================================================
        tft.fillRect(20, 195, 120, 30, TFT_NAVY);

        tft.setTextColor(TFT_CYAN, TFT_NAVY);

        tft.setTextSize(2);

        tft.setTextDatum(MC_DATUM);

        tft.drawString(temperatura, 80, 210);

        // =====================================================
        // CLIMA NA TELA
        // =====================================================
        tft.fillRect(140, 195, 160, 30, TFT_NAVY);

        tft.setTextColor(TFT_YELLOW, TFT_NAVY);

        tft.setTextSize(1);

        tft.drawString(clima, 220, 210);
      }
      else {

        Serial.println("Erro JSON");
      }
    }
    else {

      Serial.println("Erro HTTP GET");
    }

    https.end();
  }
}