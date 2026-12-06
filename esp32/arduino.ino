
#include <WiFi.h>
#include <PubSubClient.h>
#include <esp_mac.h>

const char* WIFI_SSID = "";
const char* WIFI_PASS = "";

const char* MQTT_HOST = "";
const uint16_t MQTT_PORT = ;


const int PIN_TRIG = 5;
const int PIN_ECHO = 18;   

const float UMBRAL_OCUPADO = 150.0;  
const float UMBRAL_LIBRE   = 150.0;  

const unsigned long INTERVALO_LECTURA_MS = 500;
const unsigned long LATIDO_MS = 30000;  

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

String topico;
String clientId;
bool ocupado = false;
bool estadoInicial = true;
unsigned long ultimaLectura = 0;
unsigned long ultimoEnvio = 0;

void conectarWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.printf("Conectando a WiFi %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
    if (millis() - t0 > 20000) {  
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
      t0 = millis();
    }
  }
  Serial.printf("\nWiFi OK, IP: %s\n", WiFi.localIP().toString().c_str());
}

void conectarMQTT() {
  while (!mqtt.connected()) {
    conectarWiFi();
    Serial.print("Conectando a MQTT... ");
    if (mqtt.connect(clientId.c_str())) {
      Serial.println("OK");
    } else {
      Serial.printf("fallo (rc=%d), reintento en 3 s\n", mqtt.state());
      delay(3000);
    }
  }
}

float medirCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(3);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  long us = pulseIn(PIN_ECHO, HIGH, 30000);  
  if (us == 0) return -1;                    
  return us * 0.0343f / 2.0f;
}


float medirFiltrado() {
  float v[5];
  int n = 0;
  for (int i = 0; i < 5; i++) {
    float d = medirCm();
    if (d > 0) v[n++] = d;
    delay(30);
  }
  if (n == 0) return -1;
  for (int i = 0; i < n - 1; i++)
    for (int j = i + 1; j < n; j++)
      if (v[j] < v[i]) { float t = v[i]; v[i] = v[j]; v[j] = t; }
  return v[n / 2];
}

void publicarEstado() {
  const char* msg = ocupado ? "ocupado" : "libre";

  bool ok = mqtt.publish(topico.c_str(), msg, true);
  if (!ok) Serial.println("Error al publicar");
  ultimoEnvio = millis();
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);


  uint8_t m[6];
  esp_read_mac(m, ESP_MAC_WIFI_STA);
  char buf[18];
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  String mac = String(buf); 
  topico = "estacionamiento/sensores/" + mac + "/estado";
  clientId = "esp32-" + mac;

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  conectarWiFi();
  conectarMQTT();
}

void loop() {
  if (!mqtt.connected()) conectarMQTT();
  mqtt.loop();

  unsigned long ahora = millis();

  if (ahora - ultimaLectura >= INTERVALO_LECTURA_MS) {
    ultimaLectura = ahora;
    float d = medirFiltrado();
    if (d > 0) {
      bool nuevo = ocupado;
      if (d < UMBRAL_OCUPADO) nuevo = true;
      else if (d > UMBRAL_LIBRE) nuevo = false;

      if (estadoInicial || nuevo != ocupado) {
        ocupado = nuevo;
        estadoInicial = false;
        Serial.printf("Distancia: %.1f cm\n", d);
        publicarEstado();
      }
    }
  }

  if (!estadoInicial && millis() - ultimoEnvio >= LATIDO_MS) {
    publicarEstado();
  }
}