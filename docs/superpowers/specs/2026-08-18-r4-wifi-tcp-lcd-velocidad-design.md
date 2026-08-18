# Robot teleoperado v2 (WiFi TCP + LCD + velocidad)

Fecha: 2026-08-18  
Estado: aprobado (diseño en chat)  
Versión: v2  
Sustituye: enlace UART de `2026-08-13-robot-teleoperado-web-design.md`. La CAM, la web en el ESP y un operador en la LAN se mantienen.

## 1. Propósito

Misma demo educativa: un operador en la LAN abre la página del ESP32 orquestador, ve el MJPEG de la CAM y manda el chasis. El enlace **ESP32 orquestador ↔ Uno R4 WiFi va sin cable**. El R4 pinta un LCD 16×2 I2C y regula PWM de ambos motores con una barra 0–100 %.

**Listo significa:** en la misma WiFi, la página mueve el robot por TCP, el slider cambia velocidad en caliente, Enviar muestra texto en el LCD, y cortar la pestaña o el TCP deja los motores en `PARADO`.

## 2. Decisiones ya cerradas

| Tema | Decisión |
|------|----------|
| Enlace motores | WiFi TCP, no UART, no Bluetooth/BLE |
| Red | Las tres placas y el navegador en el mismo AP (STA). El ESP no es access point |
| Dirección TCP | ESP es servidor en puerto **9000**. El R4 es cliente |
| Hallar el ESP | IP del orquestador en secrets del R4 (la misma que abre el navegador) |
| Protocolo | Una línea de texto + `\n`. Sin JSON |
| LCD | 1602A azul RoHS con backpack I2C (SDA, SCL, VCC, GND) |
| Velocidad | Un slider 0–100 %, mismo PWM en ENA y ENB. Por defecto **50 %**. Efecto inmediato si ya hay movimiento |
| Keep-alive | El ESP manda `HB` cada 500 ms por TCP. El R4 para a los ~2 s sin tráfico |
| CAM | Firmware actual, sin reescribir |
| Fuera de v2 | BLE, UART entre placas, MQTT, VPS, HTTPS, dos sliders, UTF-8 en el LCD, ACK, varios operadores |

## 3. Arquitectura

Tres caminos independientes. El orquestador no toca el video; la CAM no toca los motores.

```text
[Navegador en la misma WiFi]
        |                         |
        | HTTP  (página :80)      | HTTP MJPEG (video)
        | WebSocket (/ws)         |
        v                         v
[ESP32 orquestador]          [ESP32-CAM]
  HTML + mandos + slider       firmware existente
  + caja de texto LCD
  filtra y escribe TCP :9000
        |
        | TCP texto + \n  (mismo SSID)
        v
[Arduino Uno R4 WiFi] --> [L298N] --> motores
        |
        +--> LCD 1602 I2C
```

1. **Página** — `http://IP-del-ESP-orquestador/`
2. **Comandos** — WebSocket `/ws` → filtro en el ESP → TCP :9000 → R4
3. **Video** — `<img>` a la URL de la CAM; campo editable; `localStorage`

No hay GND común obligatorio entre ESP y R4: no hay cable de datos. El R4 y el L298N sí comparten GND.

## 4. Componentes

### 4.1 ESP32-CAM

Sin cambios respecto a v1. Misma WiFi. Stream HTTP ya conocido.

### 4.2 ESP32 orquestador

- STA en la WiFi del aula.
- HTTP :80 y WebSocket `/ws` (un cliente de mando).
- Servidor TCP puerto **9000**, un cliente de motores (el R4). Si entra otro, se cierra el anterior.
- `Serial` USB solo para logs.
- Quitar el puente UART (`Serial2` GPIO17). No hay hilo a motores.
- Si no hay cliente TCP, los mandos del WS no se encolan; se loguea y se descartan. El R4 parará por timeout de `HB`.

Stack: Arduino core ESP32 + ESPAsyncWebServer + AsyncWebSocket. TCP con `WiFiServer` / `WiFiClient` del core.

### 4.3 Uno R4 WiFi + L298N + LCD

PlatformIO: placa `uno_r4_wifi` (Renesas), no AVR/`SoftwareSerial`.

- STA con el mismo SSID/clave que el orquestador.
- Cliente TCP hacia `ORQUESTADOR_IP:9000`. Reintento si falla.
- Lee líneas del socket (y USB Serial para depurar a mano).
- L298N, mismos pines que v1:

| Señal L298N | Pin R4 |
|-------------|--------|
| ENA         | D5     |
| IN1         | D6     |
| IN2         | D7     |
| IN3         | D8     |
| IN4         | D9     |
| ENB         | D3     |

ENA y ENB son **PWM** (`analogWrite`, 0–255). IN1–IN4 siguen digitales.

- LCD I2C: VCC 5 V, GND, SDA (A4), SCL (A5). Probar direcciones **0x27** y **0x3F**.
- USB Serial: logs (`OK FWD`, `OK SPD 50`, `IGN …`). No es el enlace al ESP.
- Stack WiFi: `WiFiS3` + `WiFiClient`. LCD: `LiquidCrystal_I2C` (o equivalente HD44780 I2C).

### 4.4 Energía

- Motores con alimentación propia en el L298N. No usar el 5 V USB para motores.
- LCD y lógica del R4 desde el 5 V de la placa / USB.
- ESP32 con su propia alimentación.

### 4.5 Interfaz web

Se mantiene video, URL de CAM, Iniciar / Parar y el pad.

Añadir debajo del pad:

- **Barra** 0–100 con el porcentaje visible. Valor inicial **50**. Al arrastrar envía `SPD n` (como mucho ~10 Hz). Al conectar el WebSocket envía un `SPD` con el valor actual.
- **Caja de texto** + botón **Enviar** (Enter hace lo mismo). Máximo 32 caracteres. Envía `TXT …`.

Indicador WS conectado / desconectado, como hoy. Sin login.

## 5. Protocolo

Una línea UTF-8, una palabra o prefijo, termina en `\n`. El ESP recorta `\r`. Sin JSON.

| Origen | Línea | Destino |
|--------|--------|---------|
| Iniciar | `INICIAR` | R4: `PARADO` → `LISTO` |
| Parar | `PARAR` | R4: motores off, `PARADO` |
| Flechas | `FWD` `BACK` `LEFT` `RIGHT` | R4: pines de dirección si `LISTO` |
| Slider | `SPD 50` | R4: guarda 0–100; si hay movimiento, actualiza PWM |
| Caja + Enviar | `TXT hola robot` | R4: LCD 16×2 |
| Solo ESP (no web) | `HB` | R4: reinicia watchdog; no toca motores ni LCD |

Reglas de filtro en el ESP (WebSocket → TCP):

- Mandos de movimiento: coincidencia exacta con las seis palabras.
- `SPD`: `SPD` + un espacio + entero decimal **0–100** inclusive, nada más. Fuera de rango o basura → descartar.
- `TXT`: prefijo `TXT` + un espacio; el resto es el mensaje. Recortar a **32** bytes. Solo ASCII imprimible (`0x20`–`0x7E`). El LCD HD44780 no pinta bien tildes ni `ñ`. Si el payload queda vacío (`TXT` o `TXT `), el R4 borra el LCD.
- `HB` que llegue por WebSocket se descarta. Lo genera el ESP en el socket TCP cada 500 ms si hay cliente.
- Cualquier otra línea se descarta. El ESP no calcula giros.

Mapeo PWM: `pwm = velocidad * 255 / 100` (entero). Con 50 % → 127.

Pintado LCD: caracteres 0–15 → línea 1; 16–31 → línea 2. No hay scroll. Un `TXT` nuevo sustituye el anterior. Payload vacío borra el LCD. `PARAR` no borra el LCD.

### 5.1 Estados en el R4

```text
PARADO --INICIAR--> LISTO
LISTO  --FWD|BACK|LEFT|RIGHT--> aplica IN* y PWM según velocidad (sigue LISTO)
LISTO  --SPD n--> guarda n; si hay movimiento, reescribe ENA/ENB
LISTO  --PARAR--> PWM 0, IN* LOW, PARADO
PARADO --flechas--> ignorar (sí acepta SPD y TXT)
PARADO --SPD n--> guarda n, motores siguen off
cualquier estado --PARAR--> PARADO
cualquier estado --HB--> solo watchdog
cualquier estado --TXT--> solo LCD
```

`INICIAR` no mueve ruedas. Velocidad inicial al arranque: **50**, aunque la web aún no haya mandado `SPD`.

Cinemática igual que v1 (diferencial, click-y-sigue). En `PARADO`, `analogWrite` 0 en ENA y ENB.

### 5.2 Keep-alive y failsafe

- Con cliente TCP conectado, el ESP escribe `HB\n` cada 500 ms.
- Cualquier línea válida en el R4 (comando, `SPD`, `TXT` o `HB`) reinicia el reloj.
- Si pasan **2000 ms** sin línea, o el socket se cierra / `connected()` es falso: `PARADO`, PWM 0.
- El R4 reconecta al `:9000` con espera (no saturar el AP).

Esto conserva “un toque, sigue hasta Parar” sin dejar el robot ciego si se cae el WiFi del ESP.

## 6. Errores y seguridad mínima

| Evento | Comportamiento |
|--------|----------------|
| Arranque R4 | `PARADO`, velocidad 50 %, LCD línea 1 `R4 listo` (comprueba I2C), PWM 0 |
| WS se cierra | ESP envía `PARAR\n` por TCP si hay cliente. El TCP y el `HB` siguen vivos para el siguiente operador |
| ESP pierde el AP | No puede avisar ni mandar `HB`; el R4 para por timeout |
| R4 pierde WiFi o TCP | `PARADO` al instante |
| Segunda pestaña | Cierra la anterior, `PARAR` por TCP, acepta el nuevo WS |
| Segundo R4 al :9000 | Cierra el TCP anterior (un chasis) |
| `SPD` inválido o basura | Descartar; no cambiar estado |
| LCD ausente o I2C rara | Motores y TCP siguen; se prueban `0x27` y `0x3F` |
| Stream CAM caído | Imagen rota; mandos, slider y texto siguen |
| Nadie pulsa Parar | Sigue hasta Parar, corte WS, corte TCP, o timeout de `HB` |

Un solo cliente de mando WS y un solo cliente TCP de motores.

## 7. Estructura del repo

```text
firmware/arduino-motores/     R4 WiFi: TCP, L298N PWM, LCD I2C
firmware/esp32-orquestador/   WiFi, HTTP, WS, servidor TCP :9000
firmware/esp32-cam/           sin cambios
firmware/shared/              filtro de líneas (mandos, SPD, TXT)
web/                          fuente HTML; el ESP la embebe
tests/test_protocol.cpp       host: estados, SPD, TXT, HB
```

Secrets (no commitear valores reales de red):

- Orquestador: `WIFI_SSID`, `WIFI_PASSWORD` (ya existe).
- R4: mismo SSID/clave más `ORQUESTADOR_IP`.

## 8. Plan de pruebas

1. **Protocolo en host** — ampliar `tests/test_protocol.cpp`: `SPD` 0/50/100 y rechazo 101; `SPD` en movimiento cambia el PWM lógico y no la dirección; `TXT` parte en dos líneas de 16; `HB` no mueve pines ni estado; flechas en `PARADO` siguen ignoradas.
2. **R4 + L298N, sin ESP** — USB Serial: `INICIAR`, `SPD 50`, `FWD`, `SPD 80` (debe notarse), `PARAR`. Chasis levantado.
3. **LCD** — `TXT hola` / 32 caracteres; comprobar wrap 16+16.
4. **TCP** — R4 al AP, conecta a la IP del ESP:9000. Log USB del ESP al recibir WS y al escribir TCP.
5. **Cadena de mando** — Iniciar → flecha → ruedas; slider en marcha cambia velocidad; Parar detiene; cerrar pestaña detiene.
6. **Failsafe** — apagar WiFi del teléfono o resetear el ESP: el R4 para en ~2 s.
7. **Video** — igual que v1; fallo de imagen ≠ fallo de mandos.

## 9. Fuera de alcance (v2)

- Bluetooth / BLE
- UART entre ESP y R4
- VPS, MQTT, HTTPS, acceso fuera de la LAN
- Hold-to-move, joystick, un slider por motor
- Caracteres no ASCII en el LCD
- ACK R4 → ESP
- Reescribir la CAM
- Autenticación

## 10. Criterio de aceptación

En la misma WiFi:

1. La CAM sigue en la página.
2. Iniciar + flecha mueve; Parar detiene.
3. El slider parte en 50 % y, con el robot andando, cambia la velocidad sin otro botón.
4. Enviar texto ASCII (≤32) lo muestra el 1602 en una o dos líneas.
5. Cerrar la pestaña detiene los motores.
6. Sin cable de datos entre ESP32 orquestador y R4.
7. Si se pierde el enlace TCP, el R4 deja los motores en `PARADO`.
