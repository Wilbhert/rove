# Robot teleoperado educativo (web + video + UART)

Fecha: 2026-08-13  
Estado: aprobado  
Versión: v1 (demo educativa)

## 1. Propósito

Demostrar, en la misma WiFi, control remoto de un chasis y streaming de video en vivo.

Un operador abre una página servida por un ESP32, ve la cámara, pulsa Iniciar / Parar / flechas, y las ruedas se mueven. No es un producto de vigilancia ni control por internet.

**Listo significa:** un operador en la LAN abre `http://IP-del-ESP-orquestador/`, ve el MJPEG de la ESP32-CAM, y mueve el robot con seis controles. El Arduino no habla WiFi; solo ejecuta comandos UART sobre el L298N.

## 2. Decisiones ya cerradas

| Tema | Decisión |
|------|----------|
| Alcance | Demo educativa, un operador, misma WiFi |
| Dónde vive la web | En el ESP32 orquestador (no VPS, no MQTT en v1) |
| Video | Independiente: HTTP MJPEG de la CAM (`http://10...` ya probado) |
| Página | `http://` sin certificado, para no bloquear el stream HTTP |
| Mandos | Iniciar, Parar, ↑ ↓ ← → |
| Enlace ESP → Arduino | UART unidireccional, texto + `\n`, 9600 8N1 |
| CAM | Firmware actual, sin reescribir |
| Velocidad | Fija; sin palanca PWM en v1 |
| Fuera de v1 | MQTT, VPS, HTTPS, control fuera de la LAN, timeout de movimiento, ACK UART, varios operadores simultáneos |

## 3. Arquitectura

Tres caminos independientes. El orquestador no toca el video; la CAM no toca los motores.

```text
[Navegador en la misma WiFi]
        |                         |
        | HTTP  (página :80)      | HTTP MJPEG (video)
        | WebSocket (/ws)         |
        v                         v
[ESP32 orquestador]          [ESP32-CAM]
  HTML + 6 botones             URL que ya funciona
  reenvía comandos UART        (firmware existente)
        |
        | UART TX→RX  (9600 8N1, solo ESP → Arduino)
        v
[Arduino] --> [L298N] --> [motores / chasis]
```

1. **Página** — `http://IP-del-ESP-orquestador/`
2. **Comandos** — WebSocket `/ws` → UART → L298N
3. **Video** — `<img>` (o equivalente MJPEG) a la URL de la CAM; campo editable por si la IP DHCP cambia

## 4. Componentes

### 4.1 ESP32-CAM

- Misma WiFi que el orquestador y el navegador.
- Sigue sirviendo el stream que ya se probó (`http://10...`, ruta la que hoy abre en el navegador, p. ej. `/stream`).
- Ningún firmware nuevo en v1.

### 4.2 ESP32 orquestador (DevKit / ESP32 clásico)

- Modo estación (STA) en la WiFi del aula/casa.
- HTTP puerto 80: sirve la UI embebida.
- WebSocket en `/ws`.
- UART de trabajo: `Serial2`, TX en **GPIO17** hacia el RX del Arduino. RX de Serial2 en GPIO16 **sin cablear** (reserva el pin, no hay ACK).
- `Serial` (USB) solo para logs.
- No conecta pines al L298N.

Stack previsto: Arduino core ESP32 + ESPAsyncWebServer + AsyncWebSocket.

### 4.3 Arduino + L298N

Placa AVR típica (Uno o Nano). Solo:

- Lee líneas UART.
- Cambia pines del L298N.
- Arranca en estado `PARADO` (motores off).

Pines L298N (evitar 0/1, reservados al USB):

| Señal L298N | Pin Arduino |
|-------------|-------------|
| ENA         | D5          |
| IN1         | D6          |
| IN2         | D7          |
| IN3         | D8          |
| IN4         | D9          |
| ENB         | D3          |

UART de trabajo: **SoftwareSerial RX en D10**. TX del Arduino no se usa. Así 0/1 quedan libres para programar por USB.

Velocidad v1: ENA y ENB en `HIGH` con `digitalWrite` cuando hay movimiento; `LOW` en `PARADO`. Sin PWM.

### 4.4 Energía y niveles

- GND común: ESP32, Arduino, L298N.
- Motores con alimentación propia en el L298N (p. ej. 12 V). No alimentar motores desde el 5 V del USB.
- UART **solo ESP TX → Arduino RX**. El 3.3 V del ESP es un HIGH válido en Arduino 5 V.
- **No** cablear Arduino TX → ESP RX: 5 V puede dañar el ESP32.

### 4.5 Interfaz web (dentro del ESP)

- Área de video (URL de CAM pegable; persistir en `localStorage` del navegador).
- Seis botones: Iniciar, Parar, ↑, ↓, ←, →.
- Indicador: WebSocket conectado / desconectado.
- Sin login.

## 5. Protocolo y flujo de datos

Un toque de botón:

```text
Botón → texto WebSocket → ESP (filtra) → "CMD\n" por UART → Arduino → pines L298N
```

Palabras exactas (UTF-8, una palabra, sin JSON):

| Origen UI | WebSocket y UART |
|-----------|------------------|
| Iniciar   | `INICIAR`        |
| Parar     | `PARAR`          |
| ↑         | `FWD`            |
| ↓         | `BACK`           |
| ←         | `LEFT`           |
| →         | `RIGHT`          |

El ESP, si el mensaje es exactamente uno de esos seis, lo reenvía por UART con `\n`. Cualquier otro texto se descarta. El ESP **no** calcula giros; eso es del Arduino.

Baud: 9600, 8N1.

### 5.1 Estados en el Arduino

```text
PARADO --INICIAR--> LISTO
LISTO  --FWD|BACK|LEFT|RIGHT--> aplica pines (sigue LISTO)
LISTO  --PARAR--> motores off, PARADO
PARADO --flechas--> ignorar
cualquier estado --PARAR--> PARADO
```

`INICIAR` no mueve ruedas; solo habilita. Hace falta una flecha después.

### 5.2 Cinemática (dos ruedas, diferencial)

- `FWD` — ambos adelante  
- `BACK` — ambos atrás  
- `LEFT` — izquierda atrás, derecha adelante (giro sobre el sitio)  
- `RIGHT` — inversa  
- `PARAR` / entrar a `PARADO` — IN1–IN4 LOW y ENA/ENB off  

Las flechas son **click y sigue** (no hold-to-move). Sigue en esa dirección hasta otra flecha o `PARAR`.

### 5.3 Video

No forma parte del canal de comandos. Si la URL está vacía o el `<img>` falla, los botones siguen activos.

## 6. Errores y seguridad mínima

| Evento | Comportamiento |
|--------|----------------|
| Arranque Arduino | `PARADO`, motores off, aunque el ESP no tenga WiFi |
| WebSocket se cierra (pestaña, WiFi del teléfono) | ESP envía `PARAR\n` |
| ESP pierde la WiFi (STA disconnect) | ESP envía `PARAR\n` |
| UART desconectado / Arduino apagado | ESP igual transmite; no hay ACK. La UI solo muestra estado del WebSocket |
| Texto desconocido en WS o UART | Descartar; no cambiar estado |
| Segunda pestaña | El ESP cierra el cliente anterior, manda `PARAR`, acepta solo el nuevo |
| Stream de CAM caído | Imagen rota; mando intacto |
| Nadie pulsa Parar | Sigue moviéndose hasta Parar, cierre WS, o corte de batería del L298N. **Sin timeout de inactividad en v1** |

Un solo cliente de mando a la vez.

## 7. Estructura del repo (v1)

```text
firmware/arduino-motores/     sketch Arduino (UART + L298N)
firmware/esp32-orquestador/   sketch ESP32 (WiFi, HTTP, WS, UART TX)
firmware/esp32-cam/           README: dejar el firmware que ya funciona; anotar SSID y URL de stream
web/                          HTML/CSS/JS fuente; el firmware del ESP lo embebe en PROGMEM (un solo upload, sin LittleFS)
```

SSID y contraseña WiFi del orquestador: constantes en el sketch (demo). Documentar que hay que igualarlas a las de la CAM.

## 8. Plan de pruebas

Orden obligatorio: no depurar la web si el L298N aún no responde por Serial.

1. **Arduino + L298N, sin ESP** — USB, Monitor Serie 9600. `INICIAR`, `FWD`, `LEFT`, `PARAR`. Sin `INICIAR`, las flechas no mueven. Chasis levantado.
2. **UART ESP → Arduino** — TX GPIO17 → RX D10, GND común. Probar que el Arduino ejecuta líneas enviadas por el ESP (log USB del ESP). Si falla: cable, GND, baudios; no la página.
3. **Web, robot quieto** — Abrir `http://IP-del-ESP/`. Indicador WS conectado. Serial USB del ESP muestra `INICIAR`, `FWD`, etc.
4. **Cadena de mando** — Iniciar → flecha → ruedas; Parar → stop; cerrar pestaña → para solo.
5. **Video** — Pegar la URL que ya funciona en la CAM. Fallo de imagen ≠ fallo de botones.
6. **Dos pestañas** — La segunda toma el control; la primera se corta; el robot para un instante.

No hay CI ni tests de red externa en v1.

## 9. Fuera de alcance (v1)

- VPS, MQTT, HTTPS, acceso desde fuera de la LAN
- Hold-to-move, joystick analógico, control de velocidad
- ACK Arduino → ESP, divisor/level shifter (innecesario con UART unidireccional)
- Reescribir el firmware de la CAM
- Autenticación, varios operadores a la vez
- Timeout “N segundos sin mensaje = stop” (candidato a v2)

## 10. Criterio de aceptación

v1 está hecha cuando, en la misma WiFi:

1. La CAM muestra video en la página usando la URL HTTP ya conocida.
2. Iniciar + una flecha mueve el chasis; Parar lo detiene.
3. Cerrar la pestaña detiene los motores.
4. Una segunda pestaña desalojó a la primera y el robot no obedece a las dos a la vez.
