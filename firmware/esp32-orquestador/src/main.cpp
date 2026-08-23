#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "commands.h"
#include "wifi_secrets.h"
#include "web_page.h"

// ---------------------------------------------------------------------------
// ESP32 orquestador = el "centralita" o el árbitro.
//
// Hace tres trabajos:
//   1) Sirve la página web en el puerto 80 (HTML guardado en flash / PROGMEM).
//   2) Habla con el navegador por WebSocket en /ws (un solo mando a la vez).
//   3) Reenvía palabras por TCP al Arduino (puerto 9000) y a la CAM (9001).
//
// Según ESPAsyncWebServer: onEvent recibe CONNECT / DISCONNECT / DATA,
// ws.text(id, msg) manda texto a un cliente, y cleanupClients() limpia
// conexiones fantasma. beginResponse_P sirve el HTML desde PROGMEM.
// ---------------------------------------------------------------------------

static const int PIN_LED = 2;
static const uint16_t PUERTO_TCP = 9000;
static const uint16_t PUERTO_TCP_CAM = 9001;
static const unsigned long HB_MS = 500;
static const unsigned long STAT_MS = 500;
static const unsigned long R4_ALIVE_MS = 3000;
static const unsigned long CAM_ALIVE_MS = 5000;

// Cajón de letras hasta que llega un Enter. Igual que en el Arduino.
struct BufferLinea {
  char datos[48];
  uint8_t len;
};

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
WiFiServer tcp(PUERTO_TCP);
WiFiServer tcp_cam(PUERTO_TCP_CAM);
WiFiClient r4;
WiFiClient cam;

uint32_t mando_id = 0;
volatile bool hay_cmd = false;
char cmd_pendiente[48];
unsigned long led_apagar = 0;
unsigned long hb_proximo = 0;
unsigned long stat_proximo = 0;
unsigned long ultimo_alive_r4 = 0;
unsigned long ultimo_alive_cam = 0;
int stat_prev_ws = -1;
int stat_prev_r4 = -1;
int stat_prev_cam = -1;
BufferLinea linea_r4 = {{0}, 0};
BufferLinea linea_cam = {{0}, 0};
char ultimo_ack[48] = {0};

// Deja un mando en la bandeja para que loop() lo envíe al Arduino.
// El WebSocket corre "en segundo plano", así que no escribimos TCP aquí.
void encolar(const char* cmd) {
  strncpy(cmd_pendiente, cmd, sizeof(cmd_pendiente) - 1);
  cmd_pendiente[sizeof(cmd_pendiente) - 1] = 0;
  hay_cmd = true;
}

// Manda una línea a la cámara (LAMP / VID). Si no hay CAM, solo lo anota.
void tcp_enviar_cam(const char* cmd) {
  if (!cam.connected()) {
    Serial.print("SIN CAM ");
    Serial.println(cmd);
    return;
  }
  cam.print(cmd);
  cam.print('\n');
  cam.flush();
  Serial.print("CAM ");
  Serial.println(cmd);
}

// Manda una línea al Arduino y parpadea el LED 120 ms (como un "clic").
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

// Líneas que suben del Arduino: ALIVE actualiza el reloj;
// ACK se reenvía a la web para que vea "ACK FWD".
void procesar_uplink_r4(char* s) {
  if (es_alive(s)) {
    ultimo_alive_r4 = millis();
    return;
  }
  char cmd[48];
  if (parse_ack(s, cmd, sizeof(cmd))) {
    strncpy(ultimo_ack, s, sizeof(ultimo_ack) - 1);
    ultimo_ack[sizeof(ultimo_ack) - 1] = 0;
    Serial.print("ACK ");
    Serial.println(cmd);
    if (mando_id != 0) {
      ws.text(mando_id, s);
    }
  }
}

// Igual que arriba, pero para la cámara (CAM ALIVE o ACK LAMP/VID).
void procesar_uplink_cam(char* s) {
  if (es_cam_alive(s)) {
    ultimo_alive_cam = millis();
    return;
  }
  char cmd[48];
  if (parse_ack(s, cmd, sizeof(cmd))) {
    strncpy(ultimo_ack, s, sizeof(ultimo_ack) - 1);
    ultimo_ack[sizeof(ultimo_ack) - 1] = 0;
    Serial.print("CAM ACK ");
    Serial.println(cmd);
    if (mando_id != 0) {
      ws.text(mando_id, s);
    }
  }
}

// Lee bytes de un cliente TCP y, al ver \n, llama al handler.
// handler es un puntero a función: o procesar_uplink_r4 o procesar_uplink_cam.
void poll_tcp(WiFiClient& cli, BufferLinea& linea, void (*handler)(char*)) {
  while (cli.connected() && cli.available() > 0) {
    char c = (char)cli.read();
    if (c == '\n') {
      linea.datos[linea.len] = 0;
      if (linea.len > 0) {
        handler(linea.datos);
      }
      linea.len = 0;
    } else if (c != '\r') {
      if (linea.len < sizeof(linea.datos) - 1) {
        linea.datos[linea.len++] = c;
      } else {
        linea.len = 0;
      }
    }
  }
}

// El Arduino está "online" si el socket sigue y el último ALIVE es reciente.
int calc_r4_online() {
  return r4.connected() && ultimo_alive_r4 != 0 &&
         (millis() - ultimo_alive_r4) <= R4_ALIVE_MS;
}

// La cámara está "online" si el socket sigue y el último CAM ALIVE es reciente.
int calc_cam_online() {
  return cam.connected() && ultimo_alive_cam != 0 &&
         (millis() - ultimo_alive_cam) <= CAM_ALIVE_MS;
}

// Manda STAT a la web, pero no en cada vuelta: solo si cambió algo
// o pasaron STAT_MS. force=true lo manda ya (al conectar un navegador).
void enviar_stat(bool force) {
  if (mando_id == 0) {
    return;
  }
  int ws_on = 1;
  int r4_on = calc_r4_online();
  int cam_on = calc_cam_online();
  if (!force && ws_on == stat_prev_ws && r4_on == stat_prev_r4 &&
      cam_on == stat_prev_cam && millis() < stat_proximo) {
    return;
  }
  stat_prev_ws = ws_on;
  stat_prev_r4 = r4_on;
  stat_prev_cam = cam_on;
  stat_proximo = millis() + STAT_MS;
  char buf[32];
  formar_stat(ws_on, r4_on, cam_on, buf, sizeof(buf));
  ws.text(mando_id, buf);
}

// Si todavía no hay cliente en este puerto, acepta al que llama.
// Un robot o una cámara a la vez por puerto. setNoDelay evita retrasos.
void aceptar_cliente(WiFiServer& srv, WiFiClient& actual, const char* tag,
                     unsigned long* alive_ts) {
  if (actual.connected()) {
    return;
  }
  WiFiClient n = srv.available();
  if (!n) {
    return;
  }
  actual = n;
  actual.setNoDelay(true);
  if (alive_ts) {
    *alive_ts = 0;
  }
  Serial.print(tag);
  Serial.println(" TCP ok");
  if (strcmp(tag, "CAM") == 0 && actual.connected()) {
    ultimo_alive_cam = millis();
  }
}

// Callback del WebSocket (docs ESPAsyncWebServer):
// CONNECT = alguien abrió la página, DISCONNECT = cerró la pestaña,
// DATA = llegó un mensaje de texto (un mando).
void onWs(AsyncWebSocket* server, AsyncWebSocketClient* client, AwsEventType type,
          void* arg, uint8_t* data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    // Solo un piloto. Si entra otro, echa al anterior y para el robot.
    if (mando_id != 0 && mando_id != client->id()) {
      server->close(mando_id);
      encolar("PARAR");
    }
    mando_id = client->id();
    stat_prev_ws = -1;
    stat_prev_r4 = -1;
    stat_prev_cam = -1;
    enviar_stat(true);
    Serial.printf("WS connect %u\n", client->id());
  } else if (type == WS_EVT_DISCONNECT) {
    Serial.printf("WS disconnect %u\n", client->id());
    if (client->id() == mando_id) {
      mando_id = 0;
      encolar("PARAR");
    }
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo* info = (AwsFrameInfo*)arg;
    // Solo mensajes de texto completos en un solo frame (los mandos son cortos).
    if (info->final && info->index == 0 && info->opcode == WS_TEXT) {
      char buf[48];
      size_t n = len < sizeof(buf) - 1 ? len : sizeof(buf) - 1;
      memcpy(buf, data, n);
      buf[n] = 0;
      if (client->id() != mando_id) {
        return;
      }
      int lamp = 0;
      int vid = 0;
      if (parse_lamp(buf, &lamp)) {
        char cmd[16];
        snprintf(cmd, sizeof(cmd), "LAMP %d", lamp);
        tcp_enviar_cam(cmd);
      } else if (parse_vid(buf, &vid)) {
        char cmd[16];
        snprintf(cmd, sizeof(cmd), "VID %d", vid);
        tcp_enviar_cam(cmd);
      } else if (linea_desde_ws(buf)) {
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

// Si se cae el WiFi, frena el robot. Mejor quieto que a ciegas.
void onWifi(WiFiEvent_t event) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    encolar("PARAR");
  }
}

// setup(): apaga el detector de brown-out (a veces reinicia el ESP al WiFi),
// conecta como estación, abre TCP 9000/9001 y el HTTP+WS en el 80.
void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.begin(115200);
  delay(500);
  WiFi.onEvent(onWifi);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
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
  tcp_cam.begin();
  tcp_cam.setNoDelay(true);
  Serial.printf("TCP %u / %u\n", PUERTO_TCP, PUERTO_TCP_CAM);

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

// loop(): aceptar clientes, leer lo que suben, enviar el mando en cola,
// latir al Arduino, actualizar STAT y apagar el LED.
void loop() {
  aceptar_cliente(tcp, r4, "R4", &ultimo_alive_r4);
  aceptar_cliente(tcp_cam, cam, "CAM", &ultimo_alive_cam);
  poll_tcp(r4, linea_r4, procesar_uplink_r4);
  poll_tcp(cam, linea_cam, procesar_uplink_cam);
  if (!r4.connected()) {
    ultimo_alive_r4 = 0;
  }
  if (!cam.connected()) {
    ultimo_alive_cam = 0;
  }
  if (hay_cmd) {
    hay_cmd = false;
    tcp_enviar(cmd_pendiente);
  }
  if (r4.connected() && millis() >= hb_proximo) {
    hb_proximo = millis() + HB_MS;
    r4.print("HB\n");
  }
  enviar_stat(false);
  if (led_apagar != 0 && millis() >= led_apagar) {
    digitalWrite(PIN_LED, LOW);
    led_apagar = 0;
  }
  ws.cleanupClients();
}
