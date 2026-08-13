#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "commands.h"
#include "wifi_secrets.h"
#include "web_page.h"

static const int PIN_UART_RX_UNUSED = 16;
static const int PIN_UART_TX = 17;
static const int PIN_LED = 2;

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

uint32_t mando_id = 0;
volatile bool hay_cmd = false;
char cmd_pendiente[16];
unsigned long led_apagar = 0;

void encolar(const char* cmd) {
  strncpy(cmd_pendiente, cmd, sizeof(cmd_pendiente) - 1);
  cmd_pendiente[sizeof(cmd_pendiente) - 1] = 0;
  hay_cmd = true;
}

void uart_enviar(const char* cmd) {
  digitalWrite(PIN_LED, HIGH);
  led_apagar = millis() + 120;
  Serial2.print(cmd);
  Serial2.print('\n');
  Serial.print("UART ");
  Serial.println(cmd);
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
      char buf[16];
      size_t n = len < sizeof(buf) - 1 ? len : sizeof(buf) - 1;
      memcpy(buf, data, n);
      buf[n] = 0;
      if (comando_permitido(buf) && client->id() == mando_id) {
        encolar(buf);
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
  Serial2.begin(9600, SERIAL_8N1, PIN_UART_RX_UNUSED, PIN_UART_TX);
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
  if (hay_cmd) {
    hay_cmd = false;
    uart_enviar(cmd_pendiente);
  }
  if (led_apagar != 0 && millis() >= led_apagar) {
    digitalWrite(PIN_LED, LOW);
    led_apagar = 0;
  }
  ws.cleanupClients();
}
