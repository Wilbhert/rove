# Robot teleoperado web Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Un operador en la misma WiFi abre `http://IP-del-ESP-orquestador/`, ve el MJPEG de la ESP32-CAM y mueve el chasis con Iniciar / Parar / flechas, reenviados por UART al Arduino + L298N.

**Architecture:** Tres caminos independientes. El ESP32 orquestador sirve HTML y recibe WebSocket; reenvía solo seis palabras por `Serial2` (GPIO17 TX) al Arduino. El Arduino interpreta el protocolo y pinta pines del L298N. El video no pasa por el orquestador: el navegador pide el stream HTTP de la CAM. UART unidireccional (no ACK, no TX Arduino → ESP).

**Tech Stack:** Arduino AVR (Uno/Nano) + SoftwareSerial; ESP32 Arduino core + ESPAsyncWebServer + AsyncWebSocket; HTML/JS embebido en PROGMEM; pruebas host de protocolo con `g++`; PlatformIO para compilar firmware.

**Spec:** `docs/superpowers/specs/2026-08-13-robot-teleoperado-web-design.md`

---

## File structure

Crear estos archivos. Cada uno tiene una responsabilidad.

| Path | Responsabilidad |
|------|-----------------|
| `.gitignore` | Ignorar `.pio`, binarios de test, secretos locales |
| `README.md` | Cableado, cómo flashear, cómo probar |
| `firmware/shared/commands.h` | Las 6 palabras y `comando_permitido()` |
| `firmware/arduino-motores/include/protocol.h` | Estados `PARADO`/`LISTO` y pines lógicos del L298N (sin Arduino.h) |
| `firmware/arduino-motores/src/main.cpp` | Serial USB + SoftwareSerial D10, `digitalWrite` al L298N |
| `firmware/arduino-motores/platformio.ini` | Board Uno |
| `firmware/esp32-orquestador/include/wifi_secrets.h` | SSID/clave (el operador las edita) |
| `firmware/esp32-orquestador/include/web_page.h` | HTML PROGMEM (copia de `web/index.html`) |
| `firmware/esp32-orquestador/src/main.cpp` | WiFi STA, HTTP :80, WS `/ws`, UART TX, 1 cliente, PARAR al cortar |
| `firmware/esp32-orquestador/platformio.ini` | Board esp32dev + ESPAsyncWebServer |
| `firmware/esp32-cam/README.md` | No reescribir firmware; anotar URL de stream |
| `web/index.html` | Fuente de la UI (video, URL CAM, 6 botones, estado WS) |
| `tests/test_protocol.cpp` | Tests host de `protocol.h` y `comando_permitido` |

No hay backend, ni MQTT, ni VPS.

Pines (no improvisar otros en v1):

- L298N: ENA D5, IN1 D6, IN2 D7, IN3 D8, IN4 D9, ENB D3
- Arduino UART: SoftwareSerial RX D10, TX D11 (sin cable)
- ESP32: Serial2 RX GPIO16 (sin cable), TX GPIO17 → D10
- Canal A = rueda izquierda, canal B = rueda derecha

---

### Task 1: Repositorio y esqueleto

**Files:**
- Create: `.gitignore`
- Create: `README.md` (mínimo; el cableado completo llega en Task 10)
- Modify: `docs/superpowers/specs/2026-08-13-robot-teleoperado-web-design.md` (estado ya puede decir `aprobado`)

- [ ] **Step 1: Inicializar git si no existe**

Run (PowerShell, raíz del proyecto):

```powershell
if (-not (Test-Path .git)) { git init }
```

Expected: crea `.git` o no hace nada si ya existe.

- [ ] **Step 2: Crear `.gitignore`**

```gitignore
.pio/
.vscode/
*.exe
tests/test_protocol
tests/test_protocol.exe
firmware/esp32-orquestador/include/wifi_secrets.local.h
```

- [ ] **Step 3: Crear `README.md`**

```markdown
# Robot teleoperado (v1)

Demo educativa: web en el ESP32 orquestador, video MJPEG de la ESP32-CAM, motores en Arduino + L298N.

- Spec: `docs/superpowers/specs/2026-08-13-robot-teleoperado-web-design.md`
- Plan: `docs/superpowers/plans/2026-08-13-robot-teleoperado-web.md`

Flashear y cablear: ver sección de hardware al final de este README (se completa en la última tarea).
```

- [ ] **Step 4: Commit**

```bash
git add .gitignore README.md docs/superpowers/specs/2026-08-13-robot-teleoperado-web-design.md docs/superpowers/plans/2026-08-13-robot-teleoperado-web.md
git commit -m "chore: esqueleto del repo y spec aprobada"
```

---

### Task 2: Protocolo Arduino (TDD en host)

**Files:**
- Create: `firmware/shared/commands.h`
- Create: `firmware/arduino-motores/include/protocol.h`
- Create: `tests/test_protocol.cpp`

El protocolo no incluye `Arduino.h` para poder testearlo con `g++`.

- [ ] **Step 1: Escribir el test que aún no compila / falla**

Crear `tests/test_protocol.cpp`:

```cpp
#include <cstdio>
#include <cstdlib>
#include "../firmware/shared/commands.h"
#include "../firmware/arduino-motores/include/protocol.h"

static int fails = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
      fails++;                                                                 \
    }                                                                          \
  } while (0)

static void check_off(const Robot* r) {
  CHECK(r->pins.ena == false);
  CHECK(r->pins.in1 == false);
  CHECK(r->pins.in2 == false);
  CHECK(r->pins.in3 == false);
  CHECK(r->pins.in4 == false);
  CHECK(r->pins.enb == false);
}

int main() {
  CHECK(comando_permitido("INICIAR"));
  CHECK(comando_permitido("PARAR"));
  CHECK(comando_permitido("FWD"));
  CHECK(comando_permitido("BACK"));
  CHECK(comando_permitido("LEFT"));
  CHECK(comando_permitido("RIGHT"));
  CHECK(!comando_permitido("fwd"));
  CHECK(!comando_permitido("STOP"));
  CHECK(!comando_permitido(""));

  Robot r;
  robot_init(&r);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "INICIAR") == true);
  CHECK(r.estado == ESTADO_LISTO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.pins.ena == true);
  CHECK(r.pins.enb == true);
  CHECK(r.pins.in1 == true);
  CHECK(r.pins.in2 == false);
  CHECK(r.pins.in3 == true);
  CHECK(r.pins.in4 == false);

  CHECK(robot_aplicar(&r, "BACK") == true);
  CHECK(r.pins.in1 == false);
  CHECK(r.pins.in2 == true);
  CHECK(r.pins.in3 == false);
  CHECK(r.pins.in4 == true);

  CHECK(robot_aplicar(&r, "LEFT") == true);
  CHECK(r.pins.in1 == false);
  CHECK(r.pins.in2 == true);
  CHECK(r.pins.in3 == true);
  CHECK(r.pins.in4 == false);

  CHECK(robot_aplicar(&r, "RIGHT") == true);
  CHECK(r.pins.in1 == true);
  CHECK(r.pins.in2 == false);
  CHECK(r.pins.in3 == false);
  CHECK(r.pins.in4 == true);

  CHECK(robot_aplicar(&r, "PARAR") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "PARAR") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  robot_init(&r);
  CHECK(robot_aplicar(&r, "Hola") == false);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  robot_aplicar(&r, "INICIAR");
  robot_aplicar(&r, "FWD");
  CHECK(robot_aplicar(&r, "INICIAR") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.pins.in1 == true);

  if (fails) {
    std::printf("%d checks failed\n", fails);
    return 1;
  }
  std::printf("all passed\n");
  return 0;
}
```

- [ ] **Step 2: Compilar el test y comprobar que falla**

Run:

```powershell
g++ --version
g++ -std=c++17 tests/test_protocol.cpp -o tests/test_protocol.exe
```

Expected: FAIL de compilador (`commands.h` / `protocol.h` no existen). Si `g++` no está: `winget install -e --id Mingw-w64.Mingw-w64` (o MSYS2) y reabrir la terminal.

- [ ] **Step 3: Implementar headers mínimos**

Crear `firmware/shared/commands.h`:

```cpp
#pragma once

#include <string.h>

inline int comando_permitido(const char* s) {
  if (s == 0) {
    return 0;
  }
  return strcmp(s, "INICIAR") == 0 || strcmp(s, "PARAR") == 0 ||
         strcmp(s, "FWD") == 0 || strcmp(s, "BACK") == 0 ||
         strcmp(s, "LEFT") == 0 || strcmp(s, "RIGHT") == 0;
}
```

Crear `firmware/arduino-motores/include/protocol.h`:

```cpp
#pragma once

#include <string.h>

enum Estado { ESTADO_PARADO = 0, ESTADO_LISTO = 1 };

struct MotorPins {
  bool ena;
  bool in1;
  bool in2;
  bool in3;
  bool in4;
  bool enb;
};

struct Robot {
  Estado estado;
  MotorPins pins;
};

inline void motores_off(Robot* r) {
  r->pins.ena = false;
  r->pins.in1 = false;
  r->pins.in2 = false;
  r->pins.in3 = false;
  r->pins.in4 = false;
  r->pins.enb = false;
}

inline void robot_init(Robot* r) {
  r->estado = ESTADO_PARADO;
  motores_off(r);
}

inline void aplicar_movimiento(Robot* r, const char* cmd) {
  r->pins.ena = true;
  r->pins.enb = true;
  if (strcmp(cmd, "FWD") == 0) {
    r->pins.in1 = true;
    r->pins.in2 = false;
    r->pins.in3 = true;
    r->pins.in4 = false;
  } else if (strcmp(cmd, "BACK") == 0) {
    r->pins.in1 = false;
    r->pins.in2 = true;
    r->pins.in3 = false;
    r->pins.in4 = true;
  } else if (strcmp(cmd, "LEFT") == 0) {
    r->pins.in1 = false;
    r->pins.in2 = true;
    r->pins.in3 = true;
    r->pins.in4 = false;
  } else if (strcmp(cmd, "RIGHT") == 0) {
    r->pins.in1 = true;
    r->pins.in2 = false;
    r->pins.in3 = false;
    r->pins.in4 = true;
  }
}

inline bool robot_aplicar(Robot* r, const char* cmd) {
  if (cmd == 0) {
    return false;
  }
  if (strcmp(cmd, "PARAR") == 0) {
    r->estado = ESTADO_PARADO;
    motores_off(r);
    return true;
  }
  if (strcmp(cmd, "INICIAR") == 0) {
    r->estado = ESTADO_LISTO;
    return true;
  }
  if (strcmp(cmd, "FWD") == 0 || strcmp(cmd, "BACK") == 0 ||
      strcmp(cmd, "LEFT") == 0 || strcmp(cmd, "RIGHT") == 0) {
    if (r->estado == ESTADO_LISTO) {
      aplicar_movimiento(r, cmd);
    }
    return true;
  }
  return false;
}
```

- [ ] **Step 4: Compilar y pasar tests**

```powershell
g++ -std=c++17 tests/test_protocol.cpp -o tests/test_protocol.exe
.\tests\test_protocol.exe
```

Expected: `all passed` y exit code 0.

- [ ] **Step 5: Commit**

```bash
git add firmware/shared/commands.h firmware/arduino-motores/include/protocol.h tests/test_protocol.cpp
git commit -m "feat: protocolo UART PARADO/LISTO y cinematica L298N"
```

---

### Task 3: Firmware Arduino (pines + dos Serial)

**Files:**
- Create: `firmware/arduino-motores/platformio.ini`
- Create: `firmware/arduino-motores/src/main.cpp`

- [ ] **Step 1: Crear `firmware/arduino-motores/platformio.ini`**

```ini
[env:uno]
platform = atmelavr
board = uno
framework = arduino
monitor_speed = 9600
build_flags =
  -I include
  -I ../shared
```

- [ ] **Step 2: Crear `firmware/arduino-motores/src/main.cpp`**

Lee USB (`Serial`) y SoftwareSerial (D10) con el mismo parser. Así el paso de pruebas 1 de la spec funciona sin ESP.

```cpp
#include <Arduino.h>
#include <SoftwareSerial.h>
#include "commands.h"
#include "protocol.h"

static const uint8_t PIN_ENA = 5;
static const uint8_t PIN_IN1 = 6;
static const uint8_t PIN_IN2 = 7;
static const uint8_t PIN_IN3 = 8;
static const uint8_t PIN_IN4 = 9;
static const uint8_t PIN_ENB = 3;
static const uint8_t PIN_RX_ESP = 10;
static const uint8_t PIN_TX_UNUSED = 11;

SoftwareSerial link(PIN_RX_ESP, PIN_TX_UNUSED);
Robot robot;
char linea[32];
uint8_t linea_len = 0;

void escribir_pines() {
  digitalWrite(PIN_ENA, robot.pins.ena ? HIGH : LOW);
  digitalWrite(PIN_IN1, robot.pins.in1 ? HIGH : LOW);
  digitalWrite(PIN_IN2, robot.pins.in2 ? HIGH : LOW);
  digitalWrite(PIN_IN3, robot.pins.in3 ? HIGH : LOW);
  digitalWrite(PIN_IN4, robot.pins.in4 ? HIGH : LOW);
  digitalWrite(PIN_ENB, robot.pins.enb ? HIGH : LOW);
}

void procesar_linea(char* s) {
  size_t n = strlen(s);
  while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ')) {
    s[n - 1] = 0;
    n--;
  }
  if (n == 0) {
    return;
  }
  bool ok = robot_aplicar(&robot, s);
  escribir_pines();
  Serial.print(ok ? "OK " : "IGN ");
  Serial.println(s);
}

void poll_stream(Stream& s) {
  while (s.available() > 0) {
    char c = (char)s.read();
    if (c == '\n') {
      linea[linea_len] = 0;
      procesar_linea(linea);
      linea_len = 0;
    } else if (c != '\r') {
      if (linea_len < sizeof(linea) - 1) {
        linea[linea_len++] = c;
      } else {
        linea_len = 0;
      }
    }
  }
}

void setup() {
  pinMode(PIN_ENA, OUTPUT);
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT);
  pinMode(PIN_IN4, OUTPUT);
  pinMode(PIN_ENB, OUTPUT);
  robot_init(&robot);
  escribir_pines();
  Serial.begin(9600);
  link.begin(9600);
  Serial.println("arduino-motores listo PARADO");
}

void loop() {
  poll_stream(Serial);
  poll_stream(link);
}
```

- [ ] **Step 3: Compilar**

```powershell
cd firmware/arduino-motores
pio run
```

Expected: `SUCCESS`. Si PlatformIO no está: `pip install platformio` y repetir.

- [ ] **Step 4: Commit**

```bash
git add firmware/arduino-motores/platformio.ini firmware/arduino-motores/src/main.cpp
git commit -m "feat: firmware Arduino lee UART y pinta L298N"
```

---

### Task 4: Prueba de banco Arduino (spec §8.1)

**Files:** none (hardware)

- [ ] **Step 1: Cablear L298N al Arduino**

ENA→D5, IN1→D6, IN2→D7, IN3→D8, IN4→D9, ENB→D3, GND común. Motores a OUT1-4. Alimentación de motores al bornes del L298N, **no** al 5 V USB. Chasis levantado.

- [ ] **Step 2: Flashear y abrir monitor**

```powershell
cd firmware/arduino-motores
pio run -t upload
pio device monitor -b 9600
```

Expected: línea `arduino-motores listo PARADO`.

- [ ] **Step 3: Enviar comandos por USB**

Escribir (con Enter) en este orden:

```
FWD
INICIAR
FWD
LEFT
PARAR
```

Expected:

- `FWD` → `OK FWD` y ruedas **quietas**
- `INICIAR` → `OK INICIAR` y ruedas **quietas**
- `FWD` → ambas adelante
- `LEFT` → izquierda atrás, derecha adelante
- `PARAR` → stop

- [ ] **Step 4: Commit de notas si algo de pines reales difiere**

Si un motor está invertido, no cambiar el protocolo: invertir los dos cables de ese motor en el L298N. No hay cambio de código. Si no hubo cambios: no crear commit vacío.

---

### Task 5: ESP32 — filtro de comandos + UART TX (sin web)

**Files:**
- Create: `firmware/esp32-orquestador/platformio.ini`
- Create: `firmware/esp32-orquestador/include/wifi_secrets.h`
- Create: `firmware/esp32-orquestador/src/main.cpp`

Este sketch puentea USB → Serial2 para el paso 2 de la spec (UART sin web). La web llega en Task 7 sustituyendo este `main.cpp`.

- [ ] **Step 1: Crear `firmware/esp32-orquestador/platformio.ini`**

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_deps =
  ESP32Async/ESPAsyncWebServer@^3.6.0
build_flags =
  -I include
  -I ../shared
```

- [ ] **Step 2: Crear `firmware/esp32-orquestador/include/wifi_secrets.h`**

Sustituir las cadenas por la WiFi real de la CAM (misma red).

```cpp
#pragma once

#define WIFI_SSID "TU_SSID"
#define WIFI_PASSWORD "TU_PASSWORD"
```

- [ ] **Step 3: Crear `firmware/esp32-orquestador/src/main.cpp` (puente UART)**

GPIO17 TX → D10 Arduino. GPIO16 sin cable. GND común. No conectar TX Arduino al ESP.

```cpp
#include <Arduino.h>
#include "commands.h"

static const int PIN_UART_RX_UNUSED = 16;
static const int PIN_UART_TX = 17;

char linea[32];
uint8_t linea_len = 0;

void uart_enviar(const char* cmd) {
  Serial2.print(cmd);
  Serial2.print('\n');
  Serial.print("UART ");
  Serial.println(cmd);
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, PIN_UART_RX_UNUSED, PIN_UART_TX);
  Serial.println("esp32 puente USB->UART");
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') {
      linea[linea_len] = 0;
      if (linea_len > 0 && linea[linea_len - 1] == '\r') {
        linea[linea_len - 1] = 0;
      }
      if (comando_permitido(linea)) {
        uart_enviar(linea);
      } else if (linea[0] != 0) {
        Serial.print("IGN ");
        Serial.println(linea);
      }
      linea_len = 0;
    } else if (c != '\r') {
      if (linea_len < sizeof(linea) - 1) {
        linea[linea_len++] = c;
      } else {
        linea_len = 0;
      }
    }
  }
}
```

- [ ] **Step 4: Compilar**

```powershell
cd firmware/esp32-orquestador
pio run
```

Expected: `SUCCESS`.

- [ ] **Step 5: Commit**

```bash
git add firmware/esp32-orquestador/platformio.ini firmware/esp32-orquestador/include/wifi_secrets.h firmware/esp32-orquestador/src/main.cpp
git commit -m "feat: ESP32 reenvia comandos permitidos por Serial2"
```

---

### Task 6: Prueba UART ESP → Arduino (spec §8.2)

**Files:** none (hardware)

- [ ] **Step 1: Cablear UART**

- ESP32 GPIO17 (TX) → Arduino D10 (RX)
- GND ESP32 → GND Arduino
- GPIO16 sin cable
- TX Arduino (D1 / D11) **sin** conectar al ESP

- [ ] **Step 2: Flashear ESP y abrir dos monitores**

Arduino ya flasheado (Task 4). ESP:

```powershell
cd firmware/esp32-orquestador
pio run -t upload
pio device monitor -b 115200
```

En el monitor del ESP escribir `INICIAR` y `FWD` (Enter).

Expected:

- ESP: `UART INICIAR` luego `UART FWD`
- Arduino USB 9600: `OK INICIAR` luego `OK FWD` y ruedas adelante (si L298N alimentado)

`STOP` en el ESP debe dar `IGN STOP` y no mover.

- [ ] **Step 3: No commit** (sin cambios de código si pasó)

---

### Task 7: UI web (fuente)

**Files:**
- Create: `web/index.html`

Esta es la fuente. Task 8 la copia a PROGMEM. Mismo markup en los dos sitios (no “como Task 7”: el header `web_page.h` incluye el HTML completo otra vez).

- [ ] **Step 1: Crear `web/index.html`**

```html
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Robot</title>
  <style>
    body { font-family: sans-serif; max-width: 720px; margin: 1rem auto; }
    #cam { width: 100%; background: #222; min-height: 200px; }
    .row { display: flex; gap: 0.5rem; flex-wrap: wrap; margin: 0.5rem 0; }
    button { font-size: 1.1rem; padding: 0.6rem 1rem; }
    #estado { font-weight: bold; }
    #estado.off { color: #a00; }
    #estado.on { color: #060; }
    input[type=url], input[type=text] { flex: 1; min-width: 12rem; }
  </style>
</head>
<body>
  <h1>Robot teleoperado</h1>
  <p>WebSocket: <span id="estado" class="off">desconectado</span></p>
  <div class="row">
    <input id="camurl" type="text" placeholder="http://10.x.x.x:81/stream" />
    <button type="button" id="aplicarcam">Ver cámara</button>
  </div>
  <img id="cam" alt="stream CAM">
  <div class="row">
    <button type="button" data-cmd="INICIAR">Iniciar</button>
    <button type="button" data-cmd="PARAR">Parar</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="FWD">↑</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="LEFT">←</button>
    <button type="button" data-cmd="RIGHT">→</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="BACK">↓</button>
  </div>
  <script>
    const estado = document.getElementById("estado");
    const camurl = document.getElementById("camurl");
    const cam = document.getElementById("cam");
    const saved = localStorage.getItem("cam_url") || "";
    camurl.value = saved;
    if (saved) { cam.src = saved; }

    document.getElementById("aplicarcam").onclick = function () {
      localStorage.setItem("cam_url", camurl.value);
      cam.src = camurl.value || "";
    };

    let ws;
    function setEstado(ok) {
      estado.textContent = ok ? "conectado" : "desconectado";
      estado.className = ok ? "on" : "off";
    }
    function conectar() {
      ws = new WebSocket("ws://" + location.host + "/ws");
      ws.onopen = function () { setEstado(true); };
      ws.onclose = function () {
        setEstado(false);
        setTimeout(conectar, 1000);
      };
      ws.onerror = function () { ws.close(); };
    }
    document.querySelectorAll("button[data-cmd]").forEach(function (btn) {
      btn.onclick = function () {
        if (ws && ws.readyState === 1) {
          ws.send(btn.getAttribute("data-cmd"));
        }
      };
    });
    conectar();
  </script>
</body>
</html>
```

Placeholder de URL: la que ya te funcionó en el navegador (`http://10...`). El operador la pega; no se hardcodea una IP inventada.

- [ ] **Step 2: Abrir el archivo en el navegador**

Doble clic `web/index.html`. Expected: se ven 6 botones y el campo de URL. WebSocket quedará desconectado (`ws://` contra `file://` no vale). Eso es correcto: la prueba de WS es Task 8.

- [ ] **Step 3: Commit**

```bash
git add web/index.html
git commit -m "feat: UI web video y seis mandos"
```

---

### Task 8: ESP32 sirve la página y el WebSocket

**Files:**
- Create: `firmware/esp32-orquestador/include/web_page.h`
- Modify: `firmware/esp32-orquestador/src/main.cpp` (reemplazo completo)

- [ ] **Step 1: Crear `firmware/esp32-orquestador/include/web_page.h`**

Mismo HTML que `web/index.html`, envuelto en raw string PROGMEM:

```cpp
#pragma once

static const char INDEX_HTML[] PROGMEM = R"html(
<!DOCTYPE html>
<html lang="es">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Robot</title>
  <style>
    body { font-family: sans-serif; max-width: 720px; margin: 1rem auto; }
    #cam { width: 100%; background: #222; min-height: 200px; }
    .row { display: flex; gap: 0.5rem; flex-wrap: wrap; margin: 0.5rem 0; }
    button { font-size: 1.1rem; padding: 0.6rem 1rem; }
    #estado { font-weight: bold; }
    #estado.off { color: #a00; }
    #estado.on { color: #060; }
    input[type=url], input[type=text] { flex: 1; min-width: 12rem; }
  </style>
</head>
<body>
  <h1>Robot teleoperado</h1>
  <p>WebSocket: <span id="estado" class="off">desconectado</span></p>
  <div class="row">
    <input id="camurl" type="text" placeholder="http://10.x.x.x:81/stream" />
    <button type="button" id="aplicarcam">Ver cámara</button>
  </div>
  <img id="cam" alt="stream CAM">
  <div class="row">
    <button type="button" data-cmd="INICIAR">Iniciar</button>
    <button type="button" data-cmd="PARAR">Parar</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="FWD">↑</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="LEFT">←</button>
    <button type="button" data-cmd="RIGHT">→</button>
  </div>
  <div class="row">
    <button type="button" data-cmd="BACK">↓</button>
  </div>
  <script>
    const estado = document.getElementById("estado");
    const camurl = document.getElementById("camurl");
    const cam = document.getElementById("cam");
    const saved = localStorage.getItem("cam_url") || "";
    camurl.value = saved;
    if (saved) { cam.src = saved; }

    document.getElementById("aplicarcam").onclick = function () {
      localStorage.setItem("cam_url", camurl.value);
      cam.src = camurl.value || "";
    };

    let ws;
    function setEstado(ok) {
      estado.textContent = ok ? "conectado" : "desconectado";
      estado.className = ok ? "on" : "off";
    }
    function conectar() {
      ws = new WebSocket("ws://" + location.host + "/ws");
      ws.onopen = function () { setEstado(true); };
      ws.onclose = function () {
        setEstado(false);
        setTimeout(conectar, 1000);
      };
      ws.onerror = function () { ws.close(); };
    }
    document.querySelectorAll("button[data-cmd]").forEach(function (btn) {
      btn.onclick = function () {
        if (ws && ws.readyState === 1) {
          ws.send(btn.getAttribute("data-cmd"));
        }
      };
    });
    conectar();
  </script>
</body>
</html>
)html";
```

- [ ] **Step 2: Reemplazar `firmware/esp32-orquestador/src/main.cpp`**

Un solo cliente de mando. Cola de un comando para mandar UART desde `loop()` (los callbacks del WS son async). `PARAR` al desconectar el cliente actual y al perder WiFi. Segunda pestaña: cierra la anterior y encola `PARAR` antes de aceptar la nueva.

```cpp
#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include "commands.h"
#include "wifi_secrets.h"
#include "web_page.h"

static const int PIN_UART_RX_UNUSED = 16;
static const int PIN_UART_TX = 17;

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

uint32_t mando_id = 0;
volatile bool hay_cmd = false;
char cmd_pendiente[16];

void encolar(const char* cmd) {
  strncpy(cmd_pendiente, cmd, sizeof(cmd_pendiente) - 1);
  cmd_pendiente[sizeof(cmd_pendiente) - 1] = 0;
  hay_cmd = true;
}

void uart_enviar(const char* cmd) {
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
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, PIN_UART_RX_UNUSED, PIN_UART_TX);
  WiFi.onEvent(onWifi);
  WiFi.mode(WIFI_STA);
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
    req->send_P(200, "text/html", INDEX_HTML);
  });
  server.begin();
}

void loop() {
  if (hay_cmd) {
    hay_cmd = false;
    uart_enviar(cmd_pendiente);
  }
  ws.cleanupClients();
}
```

- [ ] **Step 3: Editar SSID real y compilar**

Poner la misma WiFi que la CAM en `wifi_secrets.h`. Luego:

```powershell
cd firmware/esp32-orquestador
pio run
```

Expected: `SUCCESS`.

- [ ] **Step 4: Flashear y prueba web sin exigir ruedas (spec §8.3)**

```powershell
pio run -t upload
pio device monitor -b 115200
```

Anotar la IP. En el PC (misma WiFi) abrir `http://ESA_IP/`.

Expected:

- Indicador **conectado**
- Pulsar Iniciar y ↑ → monitor ESP muestra `UART INICIAR` y `UART FWD`
- Campo CAM: pegar la URL que ya te funciona; el video no debe bloquear los botones si la URL está mal

- [ ] **Step 5: Commit**

```bash
git add firmware/esp32-orquestador/include/web_page.h firmware/esp32-orquestador/src/main.cpp firmware/esp32-orquestador/include/wifi_secrets.h
git commit -m "feat: ESP32 sirve UI HTTP y reenvia WebSocket a UART"
```

No commitear contraseñas reales si el remoto es público: deja `TU_SSID` en git y usa valores locales sin `git add` de secretos, o no subas el repo. En v1 educativa local, commitear el SSID del aula es aceptable si el usuario lo decide.

---

### Task 9: Cadena completa, dos pestañas y corte de pestaña (spec §8.4 §8.6 §10)

**Files:** none (hardware + aceptación)

- [ ] **Step 1: Cadena de mando**

UART Task 6 + web Task 8. Iniciar → flecha → ruedas; Parar → stop.

Expected: igual que Task 4 pero originado en la página.

- [ ] **Step 2: Cerrar la pestaña**

Motores en movimiento, cerrar la pestaña.

Expected: ESP encola `PARAR`; ruedas paran. (El JS intenta reconectar; al no haber pestaña no hay WS. El evento disconnect del servidor es el que manda `PARAR`.)

- [ ] **Step 3: Dos pestañas**

Abrir `http://IP/` en dos pestañas.

Expected: la segunda toma el mando; la primera queda desconectada (y el JS puede reconectar y entonces **ella** pasa a ser la única: el último en conectar gana). Tras el cambio, un `PARAR` corto. Las dos no deben mover a la vez con clientes distintos: `mando_id` es uno.

Si la primera reconecta sola a los 1 s, desalojará a la segunda. Eso cumple “un solo cliente”. Para la demo: usar una pestaña, o no dejar la vieja abierta con el `setTimeout` de reconexión peleando.

Ajuste obligatorio si la reconexión automática pelea: en `web/index.html` y `web_page.h`, quitar el `setTimeout(conectar, 1000)` y dejar solo `setEstado(false)` en `onclose`. Aplicar el mismo JS en **los dos** archivos.

JS `onclose` final:

```javascript
      ws.onclose = function () {
        setEstado(false);
      };
```

Si se hace este cambio:

```bash
git add web/index.html firmware/esp32-orquestador/include/web_page.h
git commit -m "fix: no reconectar WS solo para un operador"
```

Si no hizo falta, no commit.

- [ ] **Step 4: Video (spec §8.5)**

Pegar URL real de la CAM. Expected: imagen en vivo; si se apaga la CAM, los botones siguen.

---

### Task 10: README CAM, cableado y aceptación

**Files:**
- Create: `firmware/esp32-cam/README.md`
- Modify: `README.md`

- [ ] **Step 1: Crear `firmware/esp32-cam/README.md`**

```markdown
# ESP32-CAM (v1)

No se reescribe el firmware. Usar el sketch que ya sirve el stream HTTP.

1. Misma WiFi que el ESP32 orquestador y el navegador.
2. Abrir en el PC la URL que ya funciona (ejemplo: `http://10.x.x.x:81/stream`).
3. Pegar esa URL en la página del orquestador (`Ver cámara`). Se guarda en `localStorage`.

El orquestador no habla con la CAM.
```

- [ ] **Step 2: Completar `README.md` raíz**

Reemplazar el archivo por:

```markdown
# Robot teleoperado (v1)

Demo educativa: web en el ESP32 orquestador, video MJPEG de la ESP32-CAM, motores en Arduino + L298N.

- Spec: `docs/superpowers/specs/2026-08-13-robot-teleoperado-web-design.md`

## Hardware

GND común: ESP32, Arduino, L298N.

| L298N | Arduino |
|-------|---------|
| ENA   | D5      |
| IN1   | D6      |
| IN2   | D7      |
| IN3   | D8      |
| IN4   | D9      |
| ENB   | D3      |

UART **solo** ESP32 GPIO17 (TX) → Arduino D10 (RX). GPIO16 ESP sin cable. **No** TX Arduino → ESP (5 V).

Motores: alimentación propia en el L298N. No usar el 5 V USB para motores.

Canal A = izquierda, canal B = derecha. Si un motor gira al revés, invertir sus dos cables en el L298N.

## Firmware

```text
firmware/arduino-motores      pio run -t upload
firmware/esp32-orquestador    editar include/wifi_secrets.h, pio run -t upload
firmware/esp32-cam            no tocar; ver README de esa carpeta
```

Tests de protocolo (sin hardware):

```text
g++ -std=c++17 tests/test_protocol.cpp -o tests/test_protocol.exe
.\tests\test_protocol.exe
```

## Uso

1. CAM y orquestador en la misma WiFi.
2. Monitor ESP 115200: copiar la IP.
3. Navegador: `http://IP-del-ESP/`.
4. Pegar URL del stream de la CAM.
5. Iniciar, luego flechas. Parar detiene. Cerrar la pestaña detiene.

## Aceptación v1

- [ ] Video de la CAM en la página
- [ ] Iniciar + flecha mueve; Parar detiene
- [ ] Cerrar pestaña detiene motores
- [ ] Un solo operador de mando a la vez
```

- [ ] **Step 3: Commit**

```bash
git add firmware/esp32-cam/README.md README.md
git commit -m "docs: cableado, CAM existente y criterio de aceptacion"
```

---

## Self-review (plan vs spec)

| Spec | Task |
|------|------|
| Web en el ESP, no VPS/MQTT | Task 8 |
| Video independiente HTTP CAM | Task 7 UI + Task 9.4 + Task 10 |
| `http://` | Task 8 `server(80)` |
| 6 mandos + palabras exactas | `commands.h`, UI, tests |
| UART 9600 8N1 unidireccional GPIO17→D10 | Task 3, 5, 6 |
| CAM sin firmware nuevo | Task 10 README |
| ENA/ENB HIGH digital, sin PWM | `protocol.h` + `escribir_pines` |
| Pines L298N D5/D6/D7/D8/D9/D3 | Task 3 |
| SoftwareSerial D10 | Task 3 |
| PARADO/LISTO, INICIAR no mueve | tests Task 2 |
| Cinemática FWD/BACK/LEFT/RIGHT | tests Task 2 |
| Click-and-go (sin hold) | un `ws.send` por clic |
| PARAR al cerrar WS | `WS_EVT_DISCONNECT` Task 8 |
| PARAR al perder WiFi | `onWifi` Task 8 |
| Un cliente; segunda pestaña cierra la anterior | `mando_id` + Task 9 |
| Descartar desconocidos | `comando_permitido` / `robot_aplicar` false |
| Pruebas §8.1–8.6 | Tasks 4, 6, 8.4, 9 |
| Aceptación §10 | README Task 10 |
| Fuera de alcance MQTT/VPS/HTTPS/timeout/ACK | no hay tasks |

Sin placeholders TBD. Nombres estables: `comando_permitido`, `robot_aplicar`, `uart_enviar`, `encolar`, `mando_id`.
