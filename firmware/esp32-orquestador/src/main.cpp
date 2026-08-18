#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "commands.h"
#include "wifi_secrets.h"
#include "web_page.h"

static const int PIN_LED = 2;
static const uint16_t PUERTO_TCP = 9000;
static const unsigned long HB_MS = 500;

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
WiFiServer tcp(PUERTO_TCP);
WiFiClient r4;

uint32_t mando_id = 0;
volatile bool hay_cmd = false;
char cmd_pendiente[48];
unsigned long led_apagar = 0;
unsigned long hb_proximo = 0;

void encolar(const char* cmd) {
  strncpy(cmd_pendiente, cmd, sizeof(cmd_pendiente) - 1);
  cmd_pendiente[sizeof(cmd_pendiente) - 1] = 0;
  hay_cmd = true;
}

void tcp_enviar(const char* cmd) {
  digitalWrite(PIN_LED, HIGH);
  led_apagar = millis() + 120;
  if (!r4.connected()) {
    Serial.print("SIN R4 ");
    Serial.println(cmd);
    return;
  }
  r4.print(cmd);
  r4.print('\n');
  Serial.print("TCP ");
  Serial.println(cmd);
}

void aceptar_r4() {
  WiFiClient n = tcp.available();
  if (!n) {
    return;
  }
  if (r4.connected()) {
    r4.stop();
  }
  r4 = n;
  r4.setNoDelay(true);
  hb_proximo = millis();
  Serial.println("R4 TCP ok");
}

void onWs(AsyncWebSocket* server, AsyncWebSocketClient* client, AwsEventType type,
          void* arg, uint8_t* data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    if (mando_id != 0 && mando_id != client->id()) {
      server->close(mando_id);
      encolar("PARAR");
    }
    mando_id = client->id();
    Serial.printf("WS connect %u\n", client->id());
  } else if (type == WS_EVT_DISCONNECT) {
    Serial.printf("WS disconnect %u\n", client->id());
    if (client->id() == mando_id) {
      mando_id = 0;
      encolar("PARAR");
    }
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo* info = (AwsFrameInfo*)arg;
    if (info->final && info->index == 0 && info->opcode == WS_TEXT) {
      char buf[48];
      size_t n = len < sizeof(buf) - 1 ? len : sizeof(buf) - 1;
      memcpy(buf, data, n);
      buf[n] = 0;
      if (linea_desde_ws(buf) && client->id() == mando_id) {
        char txt[33];
        if (extraer_txt(buf, txt, sizeof(txt))) {
          if (txt[0] == 0) {
            encolar("TXT");
          } else {
            char cmd[48];
            snprintf(cmd, sizeof(cmd), "TXT %s", txt);
            encolar(cmd);
          }
        } else {
          encolar(buf);
        }
      }
    }
  }
}

void onWifi(WiFiEvent_t event) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    encolar("PARAR");
  }
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.begin(115200);
  delay(500);
  WiFi.onEvent(onWifi);
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_11dBm);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("IP ");
  Serial.println(WiFi.localIP());

  tcp.begin();
  tcp.setNoDelay(true);
  Serial.printf("TCP %u\n", PUERTO_TCP);

  ws.onEvent(onWs);
  server.addHandler(&ws);
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
    AsyncWebServerResponse* res = req->beginResponse_P(200, "text/html", INDEX_HTML);
    res->addHeader("Cache-Control", "no-store, no-cache, must-revalidate");
    res->addHeader("Pragma", "no-cache");
    req->send(res);
  });
  server.begin();
}

void loop() {
  aceptar_r4();
  if (hay_cmd) {
    hay_cmd = false;
    tcp_enviar(cmd_pendiente);
  }
  if (r4.connected() && millis() >= hb_proximo) {
    hb_proximo = millis() + HB_MS;
    r4.print("HB\n");
  }
  if (led_apagar != 0 && millis() >= led_apagar) {
    digitalWrite(PIN_LED, LOW);
    led_apagar = 0;
  }
  ws.cleanupClients();
}
