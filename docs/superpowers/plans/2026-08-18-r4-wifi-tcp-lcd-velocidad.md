# R4 WiFi TCP + LCD + velocidad Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** El ESP32 orquestador reenvía mandos, velocidad y texto por TCP al Uno R4 WiFi, que mueve el L298N con PWM y pinta un LCD 1602 I2C, sin cable UART.

**Architecture:** El navegador sigue hablando WebSocket con el ESP. El ESP filtra líneas y las escribe a un servidor TCP `:9000`. El R4 es cliente WiFi, parsea las mismas líneas, aplica estados `PARADO`/`LISTO`, PWM en ENA/ENB y texto en el LCD. Un `HB` cada 500 ms mantiene el failsafe de 2 s.

**Tech Stack:** ESP32 Arduino + ESPAsyncWebServer; Uno R4 WiFi (`renesas-ra`, `WiFiS3`, `LiquidCrystal_I2C`); protocolo C en headers compartidos; tests host con `g++`.

**Spec:** `docs/superpowers/specs/2026-08-18-r4-wifi-tcp-lcd-velocidad-design.md`

## Global Constraints

- Enlace motores: WiFi TCP puerto **9000**, ESP servidor, R4 cliente. No UART entre placas. No BLE.
- Misma WiFi STA (aula). El ESP no es access point.
- Protocolo: una línea + `\n`, sin JSON. Palabras `INICIAR` `PARAR` `FWD` `BACK` `LEFT` `RIGHT`, más `SPD n`, `TXT …`, `HB`.
- Velocidad por defecto **50**. PWM: `pwm = velocidad * 255 / 100` (entero). Slider 0–100, ~10 Hz.
- LCD 1602 I2C, SDA/SCL, direcciones `0x27` y `0x3F`. Texto ASCII max 32, wrap 16+16.
- `HB` cada 500 ms solo desde el ESP (no desde WS). R4: 2000 ms sin línea → `PARADO`.
- L298N: ENA D5, IN1 D6, IN2 D7, IN3 D8, IN4 D9, ENB D3.
- Un cliente WS y un cliente TCP. CAM sin cambios.
- Host Windows: PowerShell. No commitear secretos reales de red.

---

## File structure

| Path | Responsabilidad |
|------|-----------------|
| `firmware/shared/commands.h` | Filtro de líneas: 6 mandos, `parse_spd`, `extraer_txt`, `linea_desde_ws`, `es_hb`, `lcd_partir` |
| `firmware/arduino-motores/include/protocol.h` | Estado robot, `velocidad`, `marcha`, PWM lógico, `robot_aplicar` |
| `tests/test_protocol.cpp` | Tests host del protocolo v2 |
| `web/index.html` | Fuente UI: pad + slider + caja LCD |
| `firmware/esp32-orquestador/include/web_page.h` | Misma UI embebida PROGMEM |
| `firmware/esp32-orquestador/src/main.cpp` | WiFi, HTTP, WS, TCP :9000, `HB`, sin UART |
| `firmware/arduino-motores/platformio.ini` | Board `uno_r4_wifi` |
| `firmware/arduino-motores/include/wifi_secrets.h` | SSID, clave, `ORQUESTADOR_IP` (placeholders) |
| `firmware/arduino-motores/src/main.cpp` | WiFiS3, TCP cliente, PWM, LCD, failsafe |
| `README.md` | Cableado v2, flasheo, aceptación |
| `.gitignore` | `wifi_secrets.local.h` del R4 |

Nombres estables (no renombrar): `comando_permitido`, `linea_desde_ws`, `parse_spd`, `extraer_txt`, `es_hb`, `lcd_partir`, `pwm_desde_pct`, `robot_init`, `robot_aplicar`, `encolar`, `tcp_enviar`, `mando_id`.

---

### Task 1: Protocolo host (SPD, TXT, HB, PWM)

**Files:**
- Modify: `firmware/shared/commands.h`
- Modify: `firmware/arduino-motores/include/protocol.h`
- Modify: `tests/test_protocol.cpp`

**Interfaces:**
- Consumes: nada nuevo.
- Produces: `int comando_permitido(const char* s)`; `int es_hb(const char* s)`; `int parse_spd(const char* s, int* out)`; `int extraer_txt(const char* s, char* out, size_t cap)`; `int linea_desde_ws(const char* s)`; `void lcd_partir(const char* txt, char* l1, char* l2)` con `l1`/`l2` de 17 bytes; `uint8_t pwm_desde_pct(int pct)`; `struct Robot { Estado estado; uint8_t velocidad; bool marcha; MotorPins pins; }` con `pins.ena`/`pins.enb` tipo `uint8_t`; `void robot_init(Robot* r)`; `bool robot_aplicar(Robot* r, const char* cmd)`.

- [ ] **Step 1: Sustituir `tests/test_protocol.cpp` por tests v2**

El archivo entero queda así (los `CHECK(ena == true)` de v1 deben desaparecer: ENA es PWM 0–255):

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
  CHECK(r->pins.ena == 0);
  CHECK(r->pins.in1 == false);
  CHECK(r->pins.in2 == false);
  CHECK(r->pins.in3 == false);
  CHECK(r->pins.in4 == false);
  CHECK(r->pins.enb == 0);
  CHECK(r->marcha == false);
}

int main() {
  CHECK(comando_permitido("INICIAR"));
  CHECK(comando_permitido("PARAR"));
  CHECK(comando_permitido("FWD"));
  CHECK(!comando_permitido("fwd"));
  CHECK(!comando_permitido("SPD 50"));
  CHECK(!comando_permitido("HB"));

  CHECK(linea_desde_ws("FWD"));
  CHECK(linea_desde_ws("SPD 0"));
  CHECK(linea_desde_ws("SPD 50"));
  CHECK(linea_desde_ws("SPD 100"));
  CHECK(!linea_desde_ws("SPD 101"));
  CHECK(!linea_desde_ws("SPD50"));
  CHECK(!linea_desde_ws("SPD 50 "));
  CHECK(!linea_desde_ws("HB"));
  CHECK(linea_desde_ws("TXT"));
  CHECK(linea_desde_ws("TXT hola"));
  CHECK(!linea_desde_ws("TXT niño"));
  CHECK(!es_hb("FWD"));
  CHECK(es_hb("HB"));

  int spd = -1;
  CHECK(parse_spd("SPD 50", &spd) && spd == 50);
  CHECK(parse_spd("SPD 0", &spd) && spd == 0);
  CHECK(parse_spd("SPD 100", &spd) && spd == 100);
  CHECK(!parse_spd("SPD 101", &spd));
  CHECK(!parse_spd("SPD -1", &spd));
  CHECK(!parse_spd("HB", &spd));

  char txt[33];
  CHECK(extraer_txt("TXT", txt, sizeof(txt)) && txt[0] == 0);
  CHECK(extraer_txt("TXT ", txt, sizeof(txt)) && txt[0] == 0);
  CHECK(extraer_txt("TXT hola robot", txt, sizeof(txt)));
  CHECK(strcmp(txt, "hola robot") == 0);
  CHECK(!extraer_txt("FWD", txt, sizeof(txt)));

  char l1[17];
  char l2[17];
  lcd_partir("hola", l1, l2);
  CHECK(strcmp(l1, "hola") == 0);
  CHECK(l2[0] == 0);
  lcd_partir("0123456789ABCDEFGHIJ", l1, l2);
  CHECK(strcmp(l1, "0123456789ABCDEF") == 0);
  CHECK(strcmp(l2, "GHIJ") == 0);
  lcd_partir("", l1, l2);
  CHECK(l1[0] == 0 && l2[0] == 0);

  CHECK(pwm_desde_pct(50) == 127);
  CHECK(pwm_desde_pct(0) == 0);
  CHECK(pwm_desde_pct(100) == 255);

  Robot r;
  robot_init(&r);
  CHECK(r.estado == ESTADO_PARADO);
  CHECK(r.velocidad == 50);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "INICIAR") == true);
  CHECK(r.estado == ESTADO_LISTO);
  check_off(&r);

  CHECK(robot_aplicar(&r, "FWD") == true);
  CHECK(r.marcha == true);
  CHECK(r.pins.ena == 127);
  CHECK(r.pins.enb == 127);
  CHECK(r.pins.in1 == true);
  CHECK(r.pins.in2 == false);
  CHECK(r.pins.in3 == true);
  CHECK(r.pins.in4 == false);

  CHECK(robot_aplicar(&r, "SPD 80") == true);
  CHECK(r.velocidad == 80);
  CHECK(r.pins.ena == pwm_desde_pct(80));
  CHECK(r.pins.enb == pwm_desde_pct(80));
  CHECK(r.pins.in1 == true);

  CHECK(robot_aplicar(&r, "HB") == true);
  CHECK(r.estado == ESTADO_LISTO);
  CHECK(r.pins.in1 == true);
  CHECK(r.velocidad == 80);

  CHECK(robot_aplicar(&r, "TXT hola") == true);
  CHECK(r.pins.in1 == true);

  CHECK(robot_aplicar(&r, "BACK") == true);
  CHECK(r.pins.in1 == false);
  CHECK(r.pins.in2 == true);
  CHECK(r.pins.ena == pwm_desde_pct(80));

  CHECK(robot_aplicar(&r, "PARAR") == true);
  CHECK(r.estado == ESTADO_PARADO);
  check_off(&r);
  CHECK(r.velocidad == 80);

  CHECK(robot_aplicar(&r, "SPD 10") == true);
  CHECK(r.velocidad == 10);
  check_off(&r);

  CHECK(robot_aplicar(&r, "PARAR") == true);
  robot_init(&r);
  CHECK(robot_aplicar(&r, "Hola") == false);
  CHECK(r.estado == ESTADO_PARADO);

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

- [ ] **Step 2: Compilar y ejecutar; debe fallar**

```powershell
g++ -std=c++17 tests/test_protocol.cpp -o tests/test_protocol.exe
.\tests\test_protocol.exe
```

Expected: error de compilación (`linea_desde_ws`, `velocidad`, `ena` ya no es `bool`, etc.) o FAIL. No `all passed`.

- [ ] **Step 3: Reescribir `firmware/shared/commands.h`**

```cpp
#pragma once

#include <stddef.h>
#include <string.h>

inline int comando_permitido(const char* s) {
  if (s == 0) {
    return 0;
  }
  return strcmp(s, "INICIAR") == 0 || strcmp(s, "PARAR") == 0 ||
         strcmp(s, "FWD") == 0 || strcmp(s, "BACK") == 0 ||
         strcmp(s, "LEFT") == 0 || strcmp(s, "RIGHT") == 0;
}

inline int es_hb(const char* s) {
  return s != 0 && strcmp(s, "HB") == 0;
}

inline int ascii_ok(const char* s) {
  if (s == 0) {
    return 0;
  }
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c < 0x20 || c > 0x7E) {
      return 0;
    }
  }
  return 1;
}

inline int parse_spd(const char* s, int* out) {
  if (s == 0 || out == 0) {
    return 0;
  }
  if (strncmp(s, "SPD ", 4) != 0) {
    return 0;
  }
  const char* p = s + 4;
  if (*p == 0) {
    return 0;
  }
  int n = 0;
  int digits = 0;
  while (*p) {
    if (*p < '0' || *p > '9') {
      return 0;
    }
    n = n * 10 + (*p - '0');
    digits++;
    if (digits > 3) {
      return 0;
    }
    p++;
  }
  if (n > 100) {
    return 0;
  }
  *out = n;
  return 1;
}

inline int extraer_txt(const char* s, char* out, size_t cap) {
  if (s == 0 || out == 0 || cap == 0) {
    return 0;
  }
  out[0] = 0;
  if (strcmp(s, "TXT") == 0) {
    return 1;
  }
  if (strncmp(s, "TXT ", 4) != 0) {
    return 0;
  }
  const char* p = s + 4;
  char tmp[33];
  size_t n = 0;
  while (p[n] && n < 32) {
    tmp[n] = p[n];
    n++;
  }
  tmp[n] = 0;
  if (!ascii_ok(tmp)) {
    return 0;
  }
  size_t copy = n;
  if (copy + 1 > cap) {
    copy = cap - 1;
  }
  memcpy(out, tmp, copy);
  out[copy] = 0;
  return 1;
}

inline int linea_desde_ws(const char* s) {
  int spd;
  char buf[33];
  if (comando_permitido(s)) {
    return 1;
  }
  if (parse_spd(s, &spd)) {
    return 1;
  }
  if (extraer_txt(s, buf, sizeof(buf))) {
    return 1;
  }
  return 0;
}

inline void lcd_partir(const char* txt, char* l1, char* l2) {
  l1[0] = 0;
  l2[0] = 0;
  if (txt == 0) {
    return;
  }
  size_t n = strlen(txt);
  size_t a = n < 16 ? n : 16;
  memcpy(l1, txt, a);
  l1[a] = 0;
  if (n > 16) {
    size_t b = n - 16;
    if (b > 16) {
      b = 16;
    }
    memcpy(l2, txt + 16, b);
    l2[b] = 0;
  }
}
```

- [ ] **Step 4: Reescribir `firmware/arduino-motores/include/protocol.h`**

```cpp
#pragma once

#include <stdint.h>
#include <string.h>
#include "commands.h"

enum Estado { ESTADO_PARADO = 0, ESTADO_LISTO = 1 };

struct MotorPins {
  uint8_t ena;
  bool in1;
  bool in2;
  bool in3;
  bool in4;
  uint8_t enb;
};

struct Robot {
  Estado estado;
  uint8_t velocidad;
  bool marcha;
  MotorPins pins;
};

inline uint8_t pwm_desde_pct(int pct) {
  if (pct < 0) {
    pct = 0;
  }
  if (pct > 100) {
    pct = 100;
  }
  return (uint8_t)((pct * 255) / 100);
}

inline void motores_off(Robot* r) {
  r->pins.ena = 0;
  r->pins.in1 = false;
  r->pins.in2 = false;
  r->pins.in3 = false;
  r->pins.in4 = false;
  r->pins.enb = 0;
  r->marcha = false;
}

inline void robot_init(Robot* r) {
  r->estado = ESTADO_PARADO;
  r->velocidad = 50;
  motores_off(r);
}

inline void aplicar_pwm(Robot* r) {
  uint8_t p = pwm_desde_pct(r->velocidad);
  r->pins.ena = p;
  r->pins.enb = p;
}

inline void aplicar_movimiento(Robot* r, const char* cmd) {
  r->marcha = true;
  aplicar_pwm(r);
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
  if (es_hb(cmd)) {
    return true;
  }
  int spd = 0;
  if (parse_spd(cmd, &spd)) {
    r->velocidad = (uint8_t)spd;
    if (r->marcha) {
      aplicar_pwm(r);
    }
    return true;
  }
  char txt[33];
  if (extraer_txt(cmd, txt, sizeof(txt))) {
    return true;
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

- [ ] **Step 5: Compilar y ejecutar; debe pasar**

```powershell
g++ -std=c++17 tests/test_protocol.cpp -o tests/test_protocol.exe
.\tests\test_protocol.exe
```

Expected: `all passed`

Nota: el test `TXT niño` exige que `ascii_ok` rechace UTF-8. Si el archivo se guarda en UTF-8, `ñ` son dos bytes `0xC3 0xB1`, ambos fuera de `0x20–0x7E`. No hace falta un `ñ` en el firmware.

- [ ] **Step 6: Commit**

```powershell
git add firmware/shared/commands.h firmware/arduino-motores/include/protocol.h tests/test_protocol.cpp
git commit -m "feat: protocolo SPD TXT HB y PWM 0-100"
```

---

### Task 2: UI web (slider + texto LCD)

**Files:**
- Modify: `web/index.html`
- Modify: `firmware/esp32-orquestador/include/web_page.h`

**Interfaces:**
- Consumes: líneas `SPD n` y `TXT …` definidas en Task 1 (`linea_desde_ws`).
- Produces: página que al conectar WS envía `SPD` con el valor del slider (inicial 50); al arrastrar, `SPD n` como mucho cada 100 ms; Enviar/Enter manda `TXT ` + hasta 32 caracteres.

- [ ] **Step 1: En `web/index.html`, añadir CSS después de `.hint`**

```css
    .speed { margin: 18px 0 10px; }
    .speed label {
      display: flex; justify-content: space-between;
      color: var(--muted); font-size: .85rem; margin-bottom: 6px;
    }
    input[type=range] { width: 100%; accent-color: var(--cyan); }
    .txtrow { display: flex; gap: 8px; margin-top: 12px; }
```

- [ ] **Step 2: En el HTML, entre el `div.pad` y `p.hint`, insertar**

```html
    <div class="speed">
      <label>Velocidad <span id="veln">50</span>%</label>
      <input id="vel" type="range" min="0" max="100" value="50">
    </div>
    <div class="txtrow">
      <input id="lcdtxt" type="text" maxlength="32" placeholder="Texto LCD (ASCII)" />
      <button type="button" class="ghost" id="enviartxt">Enviar</button>
    </div>
```

- [ ] **Step 3: En el script, sustituir `conectar()` y el bloque posterior por**

Después de `document.getElementById("aplicarcam").onclick = aplicarCam;` dejar el JS así:

```javascript
    let ws;
    let lastSpd = 0;
    const vel = document.getElementById("vel");
    const veln = document.getElementById("veln");
    const lcdtxt = document.getElementById("lcdtxt");

    function setEstado(ok) {
      estado.textContent = ok ? "conectado" : "desconectado";
      pill.className = ok ? "pill on" : "pill off";
    }

    function sendSpd(force) {
      veln.textContent = vel.value;
      var now = Date.now();
      if (!force && now - lastSpd < 100) return;
      lastSpd = now;
      if (ws && ws.readyState === 1) {
        ws.send("SPD " + vel.value);
      }
    }

    function enviarTxt() {
      if (ws && ws.readyState === 1) {
        ws.send("TXT " + lcdtxt.value);
      }
    }

    function conectar() {
      ws = new WebSocket("ws://" + location.host + "/ws");
      ws.onopen = function () {
        setEstado(true);
        sendSpd(true);
      };
      ws.onclose = function () { setEstado(false); };
      ws.onerror = function () { ws.close(); };
    }

    vel.oninput = function () { sendSpd(false); };
    document.getElementById("enviartxt").onclick = enviarTxt;
    lcdtxt.addEventListener("keydown", function (e) {
      if (e.key === "Enter") {
        e.preventDefault();
        enviarTxt();
      }
    });

    document.querySelectorAll("button[data-cmd]").forEach(function (btn) {
      btn.onclick = function () {
        if (ws && ws.readyState === 1) {
          ws.send(btn.getAttribute("data-cmd"));
        }
      };
    });
    conectar();
```

Cambiar el hint a: `Misma WiFi · slider en vivo · LCD ASCII`

- [ ] **Step 4: Copiar `web/index.html` a `firmware/esp32-orquestador/include/web_page.h`**

El header debe ser exactamente:

```cpp
#pragma once

static const char INDEX_HTML[] PROGMEM = R"html(
```

luego el contenido completo de `web/index.html`, y cerrar con:

```cpp
)html";
```

Sin BOM. El HTML dentro del raw string debe coincidir con `web/index.html`.

- [ ] **Step 5: Comprobar que la UI quedó en ambos archivos**

```powershell
Select-String -Path web/index.html,firmware/esp32-orquestador/include/web_page.h -Pattern "id=`"vel`"", "SPD ", "enviartxt"
```

Expected: matches en los dos archivos (`vel`, `SPD`, `enviartxt`).

- [ ] **Step 6: Commit**

```powershell
git add web/index.html firmware/esp32-orquestador/include/web_page.h
git commit -m "feat: slider velocidad y texto LCD en la web"
```

---

### Task 3: ESP32 servidor TCP :9000

**Files:**
- Modify: `firmware/esp32-orquestador/src/main.cpp`

**Interfaces:**
- Consumes: `linea_desde_ws(const char*)` (Task 1). Buffer de mando ≥ 48 bytes para `TXT ` + 32.
- Produces: `WiFiServer tcp(9000)`; un `WiFiClient r4`; `tcp_enviar(const char* cmd)` escribe `cmd` + `\n` si hay cliente; `HB\n` cada 500 ms; al `WS_EVT_DISCONNECT` / pérdida STA encola `PARAR`; UART `Serial2` eliminado.

- [ ] **Step 1: Reemplazar `firmware/esp32-orquestador/src/main.cpp` entero**

```cpp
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
```

- [ ] **Step 2: Compilar el orquestador**

```powershell
pio run -d firmware/esp32-orquestador
```

Expected: `SUCCESS`. No debe quedar `Serial2` ni GPIO17 en `src/main.cpp`.

```powershell
Select-String -Path firmware/esp32-orquestador/src/main.cpp -Pattern "Serial2","GPIO17","linea_desde_ws","PUERTO_TCP"
```

Expected: matches de `linea_desde_ws` y `PUERTO_TCP`; cero matches de `Serial2` y `GPIO17`.

- [ ] **Step 3: Commit**

```powershell
git add firmware/esp32-orquestador/src/main.cpp
git commit -m "feat: ESP32 reenvia mandos por TCP 9000 con HB"
```

No añadir `wifi_secrets.h` si solo cambió SSID/clave locales.

---

### Task 4: Firmware Uno R4 WiFi

**Files:**
- Modify: `firmware/arduino-motores/platformio.ini`
- Create: `firmware/arduino-motores/include/wifi_secrets.h`
- Modify: `firmware/arduino-motores/src/main.cpp`
- Modify: `.gitignore`

**Interfaces:**
- Consumes: `robot_init`, `robot_aplicar`, `extraer_txt`, `lcd_partir`, `es_hb` (Tasks 1). `WIFI_SSID`, `WIFI_PASSWORD`, `ORQUESTADOR_IP`.
- Produces: cliente TCP a `ORQUESTADOR_IP:9000`; `analogWrite` ENA/ENB; LCD I2C; failsafe 2000 ms; USB Serial sigue parseando las mismas líneas.

- [ ] **Step 1: Reemplazar `firmware/arduino-motores/platformio.ini`**

```ini
[env:uno_r4_wifi]
platform = renesas-ra
board = uno_r4_wifi
framework = arduino
monitor_speed = 115200
lib_deps =
  marcoschwartz/LiquidCrystal_I2C@^1.1.4
build_flags =
  -I include
  -I ../shared
```

- [ ] **Step 2: Crear `firmware/arduino-motores/include/wifi_secrets.h` con placeholders**

```cpp
#pragma once

#define WIFI_SSID "TU_SSID"
#define WIFI_PASSWORD "TU_CLAVE"
#define ORQUESTADOR_IP "192.168.1.50"
```

El operador pone el mismo SSID/clave que el ESP y la IP que imprime el monitor 115200 del orquestador. No commitear valores reales de aula si se pueden evitar; si el archivo ya se edita en local, no incluir secretos en el commit (usar los placeholders).

Añadir al `.gitignore` existente (una línea nueva al final):

```
firmware/arduino-motores/include/wifi_secrets.local.h
```

- [ ] **Step 3: Reemplazar `firmware/arduino-motores/src/main.cpp` entero**

```cpp
#include <Arduino.h>
#include <WiFiS3.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "commands.h"
#include "protocol.h"
#include "wifi_secrets.h"

static const uint8_t PIN_ENA = 5;
static const uint8_t PIN_IN1 = 6;
static const uint8_t PIN_IN2 = 7;
static const uint8_t PIN_IN3 = 8;
static const uint8_t PIN_IN4 = 9;
static const uint8_t PIN_ENB = 3;
static const uint16_t PUERTO_TCP = 9000;
static const unsigned long TIMEOUT_MS = 2000;
static const unsigned long REINTENTO_MS = 1000;

Robot robot;
char linea[48];
uint8_t linea_len = 0;
WiFiClient cli;
unsigned long ultima_linea = 0;
unsigned long ultimo_intento = 0;
uint8_t lcd_addr = 0x27;
LiquidCrystal_I2C lcd(0x27, 16, 2);
bool lcd_ok = false;

uint8_t detectar_lcd() {
  Wire.begin();
  Wire.beginTransmission(0x27);
  if (Wire.endTransmission() == 0) {
    return 0x27;
  }
  Wire.beginTransmission(0x3F);
  if (Wire.endTransmission() == 0) {
    return 0x3F;
  }
  return 0x27;
}

void lcd_boot() {
  lcd_addr = detectar_lcd();
  lcd = LiquidCrystal_I2C(lcd_addr, 16, 2);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("R4 listo");
  lcd_ok = true;
}

void lcd_texto(const char* txt) {
  if (!lcd_ok) {
    return;
  }
  char l1[17];
  char l2[17];
  lcd_partir(txt, l1, l2);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(l1);
  lcd.setCursor(0, 1);
  lcd.print(l2);
}

void escribir_pines() {
  analogWrite(PIN_ENA, robot.pins.ena);
  digitalWrite(PIN_IN1, robot.pins.in1 ? HIGH : LOW);
  digitalWrite(PIN_IN2, robot.pins.in2 ? HIGH : LOW);
  digitalWrite(PIN_IN3, robot.pins.in3 ? HIGH : LOW);
  digitalWrite(PIN_IN4, robot.pins.in4 ? HIGH : LOW);
  analogWrite(PIN_ENB, robot.pins.enb);
}

void failsafe() {
  if (robot.estado == ESTADO_PARADO && !robot.marcha) {
    escribir_pines();
    return;
  }
  robot_aplicar(&robot, "PARAR");
  escribir_pines();
  Serial.println("FAILSAFE PARAR");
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
  ultima_linea = millis();
  bool ok = robot_aplicar(&robot, s);
  escribir_pines();
  char txt[33];
  if (extraer_txt(s, txt, sizeof(txt))) {
    lcd_texto(txt);
  }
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

void conectar_tcp() {
  if (millis() - ultimo_intento < REINTENTO_MS) {
    return;
  }
  ultimo_intento = millis();
  Serial.print("TCP ");
  Serial.println(ORQUESTADOR_IP);
  if (cli.connect(ORQUESTADOR_IP, PUERTO_TCP)) {
    cli.setNoDelay(true);
    ultima_linea = millis();
    Serial.println("TCP ok");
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
  Serial.begin(115200);
  delay(400);
  lcd_boot();
  Serial.println("arduino-motores R4 PARADO");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("WiFi");
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("IP ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi fail (USB Serial sigue activo)");
  }
}

void loop() {
  poll_stream(Serial);
  if (WiFi.status() != WL_CONNECTED) {
    failsafe();
    return;
  }
  if (!cli.connected()) {
    failsafe();
    conectar_tcp();
    return;
  }
  poll_stream(cli);
  if (millis() - ultima_linea >= TIMEOUT_MS) {
    failsafe();
  }
}
```

Ojo: `LiquidCrystal_I2C lcd(0x27, 16, 2);` se reasigna en `lcd_boot()` tras detectar `0x27`/`0x3F`. Si el compilador Renesas no genera operador de copia, sustituir el miembro global por puntero:

```cpp
LiquidCrystal_I2C* lcd = 0;

void lcd_boot() {
  lcd_addr = detectar_lcd();
  lcd = new LiquidCrystal_I2C(lcd_addr, 16, 2);
  lcd->init();
  lcd->backlight();
  lcd->clear();
  lcd->setCursor(0, 0);
  lcd->print("R4 listo");
  lcd_ok = true;
}

void lcd_texto(const char* txt) {
  if (!lcd_ok || lcd == 0) {
    return;
  }
  char l1[17];
  char l2[17];
  lcd_partir(txt, l1, l2);
  lcd->clear();
  lcd->setCursor(0, 0);
  lcd->print(l1);
  lcd->setCursor(0, 1);
  lcd->print(l2);
}
```

Usar el puntero si `pio run` falla por copia del objeto LCD.

- [ ] **Step 4: Compilar el firmware R4**

El operador debe haber editado `wifi_secrets.h` con SSID/IP reales **antes** de un upload; para solo compilar, los placeholders bastan.

```powershell
pio run -d firmware/arduino-motores
```

Expected: `SUCCESS`. Si falta el platform `renesas-ra`, `pio pkg install --platform renesas-ra` y repetir.

- [ ] **Step 5: Commit**

```powershell
git add firmware/arduino-motores/platformio.ini firmware/arduino-motores/src/main.cpp firmware/arduino-motores/include/wifi_secrets.h .gitignore
git commit -m "feat: R4 WiFi TCP, PWM L298N y LCD 1602 I2C"
```

Si `wifi_secrets.h` del R4 tiene clave real del aula, no hacer `git add` de ese archivo; dejar placeholders en el commit o no incluirlo.

---

### Task 5: README v2

**Files:**
- Modify: `README.md`

**Interfaces:**
- Consumes: pines, TCP 9000, LCD I2C, slider 50 %, failsafe (spec §4–§10).
- Produces: instrucciones sin UART entre placas.

- [ ] **Step 1: Reemplazar `README.md`**

```markdown
# Robot teleoperado (v2)

Demo educativa: web en el ESP32 orquestador, video MJPEG de la ESP32-CAM, motores y LCD en Arduino Uno R4 WiFi. Enlace orquestador ↔ R4 por TCP, sin cable de datos.

- Spec: `docs/superpowers/specs/2026-08-18-r4-wifi-tcp-lcd-velocidad-design.md`

## Hardware

R4 y L298N: GND común. El ESP32 no comparte GND con el R4.

| L298N | R4 |
|-------|-----|
| ENA   | D5  |
| IN1   | D6  |
| IN2   | D7  |
| IN3   | D8  |
| IN4   | D9  |
| ENB   | D3  |

LCD 1602 I2C: VCC 5 V, GND, SDA (A4), SCL (A5). Direcciones 0x27 o 0x3F.

Motores: alimentación propia en el L298N. No usar el 5 V USB para motores.

Canal A = izquierda, canal B = derecha. Si un motor gira al revés, invertir sus dos cables en el L298N.

## Firmware

```text
firmware/esp32-orquestador    editar include/wifi_secrets.h, pio run -t upload
                              monitor 115200: copiar IP
firmware/arduino-motores      editar include/wifi_secrets.h (mismo SSID y ORQUESTADOR_IP), pio run -t upload
firmware/esp32-cam            no tocar; ver README de esa carpeta
```

Tests de protocolo (sin hardware):

```text
g++ -std=c++17 tests/test_protocol.cpp -o tests/test_protocol.exe
.\tests\test_protocol.exe
```

## Uso

1. CAM, orquestador y R4 en la misma WiFi.
2. Monitor ESP 115200: copiar la IP al navegador y a `ORQUESTADOR_IP` del R4.
3. Navegador: `http://IP-del-ESP/`.
4. Pegar URL del stream de la CAM.
5. Iniciar, luego flechas. Slider 50 % por defecto; al arrastrar cambia PWM. Enviar texto al LCD (ASCII, 32).
6. Parar detiene. Cerrar la pestaña detiene. Si se cae el TCP, el R4 para en ~2 s.

## Aceptación v2

- [ ] Video de la CAM en la página
- [ ] Iniciar + flecha mueve; Parar detiene
- [ ] Slider en marcha cambia velocidad sin otro botón
- [ ] Enviar texto ASCII lo muestra el 1602
- [ ] Cerrar pestaña detiene motores
- [ ] Sin cable de datos ESP ↔ R4
- [ ] Cortar el enlace TCP deja motores en PARADO
```

- [ ] **Step 2: Commit**

```powershell
git add README.md
git commit -m "docs: README v2 TCP R4 LCD y slider"
```

---

## Self-review (plan vs spec)

| Spec | Task |
|------|------|
| TCP :9000 ESP servidor, R4 cliente | Task 3, Task 4 |
| No UART / no BLE | Task 3 quita `Serial2`; ningún task BLE |
| Misma WiFi STA | secrets ESP + R4 |
| `linea_desde_ws` mandos/`SPD`/`TXT`; no `HB` por WS | Task 1 + Task 3 `onWs` |
| `HB` 500 ms | Task 3 `HB_MS` |
| Timeout 2000 ms → PARADO | Task 4 `TIMEOUT_MS` |
| Slider 0–100, default 50, ~10 Hz, SPD al conectar | Task 2 |
| PWM `* 255 / 100`, 50 % → 127 | Task 1 tests |
| LCD I2C 16×2, wrap, ASCII, `R4 listo` | Task 4 `lcd_boot` / `lcd_texto` |
| Pines L298N D5/D6/D7/D8/D9/D3 | Task 4 |
| WS close → PARAR, TCP/`HB` siguen | Task 3 encola PARAR, no cierra `r4` |
| Un WS + un TCP | `mando_id` y `aceptar_r4` cierra el anterior |
| CAM sin firmware nuevo | ningún task CAM |
| Tests host SPD/TXT/HB | Task 1 |
| README aceptación §10 | Task 5 |
| Fuera de alcance BLE/UART/MQTT/UTF-8 | no hay tasks |

Sin placeholders TBD. `cmd_pendiente[48]` cubre `TXT ` + 32. `protocol.h` incluye `commands.h` (ya lo usa `main.cpp` del R4).
