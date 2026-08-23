#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "commands.h"
#include "wifi_secrets.h"

// ---------------------------------------------------------------------------
// ESP32-CAM = los "ojos" del robot.
//
// Dos trabajos independientes:
//   1) Servir video MJPEG en http://IP:81/stream (el navegador lo pide solo).
//   2) Conectarse al orquestador por TCP 9001 para LAMP / VID y mandar CAM ALIVE.
//
// Según esp32-camera: PIXFORMAT_JPEG + CAMERA_GRAB_LATEST + 2 buffers en PSRAM
// da un stream continuo. Hay que devolver cada foto con esp_camera_fb_return
// o se acaba la memoria. Preferences guarda flash/video en la NVS (como
// un mini archivo que sobrevive a un reinicio).
// ---------------------------------------------------------------------------

// AI-Thinker: GPIO33 = LED rojo de estado (activo en LOW). GPIO4 = flash del lente.
static const int PIN_STATUS = 33;
static const int STATUS_ON = LOW;
static const int STATUS_OFF = HIGH;
static const int PIN_FLASH = 4;
static const uint16_t PUERTO_ORQ = 9001;
static const unsigned long CAM_ALIVE_MS = 2000;
static const unsigned long TCP_RETRY_MS = 2000;
static const unsigned long LED_BLINK_MS = 500;
static const char* PREF_NS = "jditic";
static const char* PREF_VID = "vid";
static const char* PREF_LAMP = "lamp";

Preferences prefs;

struct BufferLinea {
  char datos[48];
  uint8_t len;
};

WebServer streamServer(81);
WiFiClient orq;
WiFiClient streamCli;
BufferLinea linea_orq = {{0}, 0};
unsigned long proximo_alive = 0;
unsigned long proximo_tcp = 0;
unsigned long led_toggle = 0;
bool status_on = false;
bool orq_ok = false;
bool flash_on = false;
bool vid_tx_on = true;
bool stream_activo = false;
bool stream_header = false;

// Mapa de pines de la placa AI-Thinker: cada Yx es un bit de la foto,
// XCLK es el reloj de la cámara, SIOD/SIOC el bus I2C del sensor.
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

// Recuerda si el video estaba on/off para el próximo encendido.
void guardar_vid(bool on) {
  prefs.begin(PREF_NS, false);
  prefs.putBool(PREF_VID, on);
  prefs.end();
}

// Recuerda si el flash estaba on/off.
void guardar_lamp(bool on) {
  prefs.begin(PREF_NS, false);
  prefs.putBool(PREF_LAMP, on);
  prefs.end();
}

// Al arrancar, lee esos recuerdos. Video default = on, flash = off.
void cargar_prefs() {
  prefs.begin(PREF_NS, true);
  vid_tx_on = prefs.getBool(PREF_VID, true);
  flash_on = prefs.getBool(PREF_LAMP, false);
  prefs.end();
}

// El LED rojo: en esta placa se enciende poniendo el pin en LOW.
void set_status_led(bool on) {
  status_on = on;
  digitalWrite(PIN_STATUS, on ? STATUS_ON : STATUS_OFF);
}

// Enciende o apaga el flash del lente (GPIO4) y lo guarda.
void set_flash(bool on) {
  flash_on = on;
  digitalWrite(PIN_FLASH, on ? HIGH : LOW);
  guardar_lamp(on);
}

// Semáforo del LED de estado:
//   sin WiFi     -> apagado
//   orquestador  -> fijo
//   WiFi sí, orq no -> parpadea (está buscando al jefe)
void status_led_tick() {
  if (WiFi.status() != WL_CONNECTED) {
    set_status_led(false);
    orq_ok = false;
    return;
  }
  if (orq_ok && orq.connected()) {
    set_status_led(true);
    return;
  }
  if (millis() >= led_toggle) {
    led_toggle = millis() + LED_BLINK_MS;
    set_status_led(!status_on);
  }
}

// Latido hacia el orquestador: "CAM ALIVE".
void enviar_cam_alive() {
  if (!orq.connected()) {
    orq_ok = false;
    return;
  }
  orq.print("CAM ALIVE\n");
  orq.flush();
  orq_ok = true;
}

// Enciende o apaga el envío de fotos. Si se apaga, cierra el cliente del stream.
void set_vid_tx(bool on) {
  vid_tx_on = on;
  guardar_vid(on);
  if (!on && stream_activo) {
    streamCli.stop();
    stream_activo = false;
    stream_header = false;
  }
}

// Confirma al orquestador: "ACK LAMP 1" / "ACK VID 0".
void enviar_ack(const char* s) {
  if (!orq.connected()) {
    return;
  }
  orq.print("ACK ");
  orq.print(s);
  orq.print('\n');
  orq.flush();
}

// Traduce las dos palabras que entiende esta placa: LAMP y VID.
void procesar_orq(char* s) {
  int lamp = 0;
  int vid = 0;
  if (parse_lamp(s, &lamp)) {
    set_flash(lamp != 0);
    Serial.print("LAMP ");
    Serial.println(lamp);
    enviar_ack(s);
  } else if (parse_vid(s, &vid)) {
    set_vid_tx(vid != 0);
    Serial.print("VID ");
    Serial.println(vid);
    enviar_ack(s);
  }
}

// Junta letras del TCP del orquestador hasta un \n y las procesa.
void poll_orq() {
  while (orq.connected() && orq.available() > 0) {
    char c = (char)orq.read();
    if (c == '\n') {
      linea_orq.datos[linea_orq.len] = 0;
      if (linea_orq.len > 0) {
        procesar_orq(linea_orq.datos);
      }
      linea_orq.len = 0;
    } else if (c != '\r') {
      if (linea_orq.len < sizeof(linea_orq.datos) - 1) {
        linea_orq.datos[linea_orq.len++] = c;
      } else {
        linea_orq.len = 0;
      }
    }
  }
}

// Intenta llamar al orquestador cada 2 s si no hay socket.
void conectar_orq() {
  if (orq.connected()) {
    return;
  }
  if (millis() - proximo_tcp < TCP_RETRY_MS) {
    return;
  }
  proximo_tcp = millis();
  orq.stop();
  Serial.print("TCP ");
  Serial.println(ORQUESTADOR_IP);
  if (orq.connect(ORQUESTADOR_IP, PUERTO_ORQ)) {
    orq.setNoDelay(true);
    proximo_alive = 0;
    Serial.println("TCP ok");
    enviar_cam_alive();
  } else {
    Serial.println("TCP fail");
  }
}

// El "turno" de la cámara con el orquestador: conectar, leer, latir.
void servicio_orq() {
  conectar_orq();
  poll_orq();
  if (orq.connected() && millis() >= proximo_alive) {
    proximo_alive = millis() + CAM_ALIVE_MS;
    enviar_cam_alive();
  }
  if (!orq.connected()) {
    orq_ok = false;
  }
}

// Configura el sensor. Con PSRAM: foto grande (SVGA) y 2 buffers.
// Sin PSRAM: foto chica (QVGA) en la RAM normal, 1 buffer.
bool init_camera() {
  camera_config_t cfg = {};
  cfg.ledc_channel = LEDC_CHANNEL_0;
  cfg.ledc_timer = LEDC_TIMER_0;
  cfg.pin_d0 = Y2_GPIO_NUM;
  cfg.pin_d1 = Y3_GPIO_NUM;
  cfg.pin_d2 = Y4_GPIO_NUM;
  cfg.pin_d3 = Y5_GPIO_NUM;
  cfg.pin_d4 = Y6_GPIO_NUM;
  cfg.pin_d5 = Y7_GPIO_NUM;
  cfg.pin_d6 = Y8_GPIO_NUM;
  cfg.pin_d7 = Y9_GPIO_NUM;
  cfg.pin_xclk = XCLK_GPIO_NUM;
  cfg.pin_pclk = PCLK_GPIO_NUM;
  cfg.pin_vsync = VSYNC_GPIO_NUM;
  cfg.pin_href = HREF_GPIO_NUM;
  cfg.pin_sccb_sda = SIOD_GPIO_NUM;
  cfg.pin_sccb_scl = SIOC_GPIO_NUM;
  cfg.pin_pwdn = PWDN_GPIO_NUM;
  cfg.pin_reset = RESET_GPIO_NUM;
  cfg.xclk_freq_hz = 20000000;
  cfg.frame_size = FRAMESIZE_SVGA;
  cfg.pixel_format = PIXFORMAT_JPEG;
  cfg.grab_mode = CAMERA_GRAB_LATEST;
  cfg.fb_location = CAMERA_FB_IN_PSRAM;
  cfg.jpeg_quality = 12;
  cfg.fb_count = 2;
  if (psramFound()) {
    cfg.jpeg_quality = 10;
    cfg.fb_count = 2;
  } else {
    cfg.frame_size = FRAMESIZE_QVGA;
    cfg.fb_location = CAMERA_FB_IN_DRAM;
    cfg.fb_count = 1;
  }
  esp_err_t err = esp_camera_init(&cfg);
  if (err != ESP_OK) {
    Serial.printf("cam init 0x%x\n", err);
    return false;
  }
  return true;
}

// Alguien abrió /stream. Guardamos ese cliente para irle mandando fotos.
void iniciar_stream() {
  if (!vid_tx_on) {
    streamServer.client().stop();
    return;
  }
  streamCli = streamServer.client();
  stream_activo = streamCli.connected();
  stream_header = false;
}

// Un frame del video tipo "película de fotos":
// primero la cabecera HTTP multipart, luego --frame + JPEG + tamaño.
// multipart/x-mixed-replace = "ve sustituyendo esta foto por la siguiente".
void stream_tick() {
  if (!vid_tx_on || !stream_activo) {
    return;
  }
  if (!streamCli.connected()) {
    stream_activo = false;
    stream_header = false;
    return;
  }
  if (!stream_header) {
    streamCli.print(
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n");
    stream_header = true;
  }
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    return;
  }
  streamCli.printf("--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", fb->len);
  streamCli.write(fb->buf, fb->len);
  streamCli.print("\r\n");
  esp_camera_fb_return(fb);
}

// setup(): LED, flash, cámara, WiFi y el mini servidor del puerto 81.
void setup() {
  Serial.begin(115200);
  pinMode(PIN_STATUS, OUTPUT);
  pinMode(PIN_FLASH, OUTPUT);
  cargar_prefs();
  set_status_led(false);
  set_flash(flash_on);
  if (!init_camera()) {
    Serial.println("Camera fail");
  } else {
    Serial.println("Camera ok");
  }
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("IP ");
  Serial.println(WiFi.localIP());
  Serial.print("Orq ");
  Serial.println(ORQUESTADOR_IP);
  Serial.println("Use http://IP:81/stream");

  streamServer.on("/stream", HTTP_GET, iniciar_stream);
  streamServer.begin(81);
}

// loop(): hablar con el orquestador, atender HTTP y empujar el siguiente JPEG.
// servicio_orq se llama dos veces para no dejar el TCP esperando durante el frame.
void loop() {
  servicio_orq();
  streamServer.handleClient();
  stream_tick();
  servicio_orq();
  status_led_tick();
}
