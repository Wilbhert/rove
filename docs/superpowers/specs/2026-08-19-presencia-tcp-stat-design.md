# Presencia TCP + STAT en UI (Opción A)

Fecha: 2026-08-19  
Estado: aprobado  
Versión: v3 (extiende v2)  
Base: `2026-08-18-r4-wifi-tcp-lcd-velocidad-design.md`

## 1. Propósito

El operador ve en la **web** si están vivos el **orquestador (WS)**, el **R4 (motores)** y la **ESP32-CAM**. Cada periférico confirma presencia al orquestador; el R4 además envía **ACK** de comandos aplicados. El **LED flash de la CAM** y la **matriz/LCD del R4** reflejan el enlace con el orquestador.

**Listo significa:** con las tres placas en la misma WiFi, la página muestra tres indicadores coherentes; la CAM enciende el LED fijo al registrarse; el R4 muestra enlace OK en matriz/LCD cuando recibe `HB`; al cortar TCP o dejar de recibir `ALIVE`/`CAM ALIVE`, la UI y los LEDs pasan a desconectado en ~3–5 s.

## 2. Decisiones

| Tema | Decisión |
|------|----------|
| Centro de estado | ESP32 orquestador |
| R4 | TCP cliente `:9000` (sin cambio de puerto). Responde `ALIVE` y `ACK …` |
| CAM | **Nuevo** firmware mínimo: TCP cliente `:9001`, línea `CAM ALIVE` |
| Video MJPEG | Sigue directo navegador → CAM; **no** pasa por el orquestador |
| Formato | Texto + `\n`. Sin JSON |
| UI | Orquestador empuja `STAT ws=… r4=… cam=…` por WebSocket |
| ACK | Solo R4 → ESP, tras comandos distintos de `HB` |
| HB | ESP → R4 cada 500 ms (igual que v2). **No** genera ACK |
| Failsafe motores | Sin cambio: ~2 s sin línea válida → `PARAR` en R4 |
| Un operador WS | Sin cambio (v2) |

## 3. Arquitectura

```text
[Navegador]
   |  WS /ws  (mandos + STAT entrante)
   v
[ESP32 orquestador]
   | TCP :9000  HB + mandos  ----->  [R4]  ALIVE + ACK
   | TCP :9001  (solo escucha) <-----  [CAM]  CAM ALIVE
   |
   (no lleva video)

[Navegador] ---- HTTP MJPEG ----> [ESP32-CAM]
```

Puertos en el orquestador:

| Puerto | Cliente | Tráfico |
|--------|---------|---------|
| **9000** | Uno R4 WiFi | Mandos, `HB` ↓ · `ALIVE`, `ACK …` ↑ |
| **9001** | ESP32-CAM | `CAM ALIVE` ↑ (solo presencia) |

Un cliente por puerto. Si entra otro, se cierra el anterior (misma regla que v2 en `:9000`).

## 4. Protocolo (líneas de texto)

### 4.1 Orquestador → R4 (sin cambio funcional)

`INICIAR` `PARAR` `FWD` `BACK` `LEFT` `RIGHT` `SPD n` `TXT …` `HB`

Filtrado WS sin cambio: el navegador **no** puede enviar `HB`, `ALIVE`, `ACK`, `STAT`, `CAM ALIVE`.

### 4.2 R4 → Orquestador (nuevo)

| Línea | Cuándo | Notas |
|-------|--------|-------|
| `ALIVE` | Cada **1000 ms** mientras TCP conectado | Independiente de `HB`; prueba enlace bidireccional |
| `ACK <cmd>` | Tras aplicar un comando **válido** que no sea `HB` | `<cmd>` = línea recibida sin `\n`, max 47 chars. Ej: `ACK FWD`, `ACK SPD 50`, `ACK TXT hola` |

Reglas:

- `HB` actualiza watchdog en R4 (`ultima_linea`) pero **no** dispara ACK.
- Comando ignorado (`IGN`) **no** envía ACK.
- `ALIVE` no resetea el failsafe de motores (solo líneas **entrantes** al R4 cuentan, como hoy).

### 4.3 CAM → Orquestador (nuevo)

| Línea | Cuándo |
|-------|--------|
| `CAM ALIVE` | Cada **2000 ms** mientras TCP `:9001` conectado |

Tras conectar, enviar la primera línea en ≤500 ms.

### 4.4 Orquestador → Navegador (nuevo)

| Línea | Cuándo |
|-------|--------|
| `STAT ws=0\|1 r4=0\|1 cam=0\|1` | Al abrir WS; luego cada **500 ms** o al cambiar cualquier bit |

- `ws=1` si hay cliente de mando conectado (el que tiene el pad).
- `r4=1` si hay TCP `:9000` **y** se recibió `ALIVE` en los últimos **3000 ms**.
- `cam=1` si hay TCP `:9001` **y** se reció `CAM ALIVE` en los últimos **5000 ms**.

El navegador **ignora** líneas que no empiecen por `STAT ` (compatible con futuros mensajes).

Opcional en UI (no en wire): mostrar último `ACK …` recibido como hint bajo los pills.

## 5. Componentes

### 5.1 `firmware/shared/commands.h`

Nuevas funciones puras (testeables en host):

- `es_alive(s)` → `strcmp(s, "ALIVE") == 0`
- `es_cam_alive(s)` → `strcmp(s, "CAM ALIVE") == 0`
- `parse_ack(s, out, cap)` → true si `ACK ` + resto copiado
- `formar_stat(ws, r4, cam, buf, cap)` → `STAT ws=… r4=… cam=…`
- `parse_stat(s, &ws, &r4, &cam)` → para tests
- `linea_desde_ws`: sigue rechazando `STAT`, `ALIVE`, `ACK*`, `CAM ALIVE`, `HB`

### 5.2 ESP32 orquestador

- Segundo `WiFiServer` en puerto **9001** y `WiFiClient cam`.
- Bucle `loop()`:
  - Aceptar/reemplazar clientes R4 y CAM.
  - Leer líneas de `r4` y `cam` (buffer 48 B, mismo patrón que R4).
  - Actualizar timestamps `ultimo_alive_r4`, `ultimo_alive_cam`.
  - Calcular flags y, si cambió o pasaron 500 ms, `ws.textAll(STAT…)` al `mando_id` (si ≠ 0).
- `tcp_enviar`: sin cambio; si no hay R4, log `SIN R4` (STAT reflejará `r4=0`).
- LED GPIO2: opcional — parpadeo corto al recibir `ALIVE`/`CAM ALIVE` (debug); no obligatorio para aceptación.

Secrets: sin cambio (CAM usa su propio `wifi_secrets.h` con `ORQUESTADOR_IP`).

### 5.3 Arduino R4 WiFi

- Timer `ALIVE` cada 1000 ms → `cli.print("ALIVE\n")` si conectado.
- Tras `procesar_linea` con `ok && !es_hb(s)` → `cli.print("ACK …\n")`.
- Estado de enlace local:
  - **Matriz:** icono `MTX_LINK` si TCP up **y** `HB` recibido en últimos 3 s; `MTX_NOLINK` si no (solo cuando no hay movimiento activo — no pisar flechas/play/stop de marcha).
  - **LCD línea 2** (16 chars): `Orq ok` / `Orq --` cuando no hay texto `TXT` en pantalla; el texto del operador sigue en l1/l2 vía `TXT`.
- Failsafe y PWM sin cambio.

### 5.4 ESP32-CAM (firmware nuevo, alcance mínimo)

Nuevo proyecto PlatformIO `firmware/esp32-cam/`:

- Placa `esp32cam` (AI-Thinker) o equivalente del usuario.
- STA WiFi + **stream MJPEG existente** (reutilizar sketch conocido del aula **o** plantilla mínima con `esp_camera` + `CameraWebServer` si ya está en el entorno).
- **Además:** `WiFiClient` a `ORQUESTADOR_IP:9001`, reintento cada 2 s.
- **LED flash (GPIO 4 en AI-Thinker):**
  - WiFi desconectado → apagado.
  - WiFi OK, TCP `:9001` down → parpadeo lento (500 ms).
  - TCP OK y orquestador “feliz” (enviando `CAM ALIVE`) → **fijo encendido**.

`include/wifi_secrets.h`: `WIFI_SSID`, `WIFI_PASSWORD`, `ORQUESTADOR_IP` (misma IP que R4 y navegador).

**Nota:** el stream HTTP de la CAM sigue en su IP/puerto habitual (ej. `:81/stream`); el TCP `:9001` es solo presencia.

### 5.5 Web (`web/index.html` + `web_page.h`)

- Tres pills en header: **Web** · **Motores** · **Cámara** (o fila compacta).
- `ws.onmessage`: si empieza por `STAT `, parsear y pintar los tres estados.
- Pill **Web** = estado WS local (`onopen`/`onclose`) — debe coincidir con `ws=` del STAT.
- Hint opcional: último `ACK …` mostrado en consola o texto pequeño bajo pills.
- Sin cambio en mandos, slider, TXT, URL CAM.

## 6. Tiempos y umbrales

| Parámetro | Valor |
|-----------|-------|
| HB ESP→R4 | 500 ms |
| ALIVE R4→ESP | 1000 ms |
| CAM ALIVE | 2000 ms |
| R4 “online” en STAT | ALIVE ≤ 3000 ms |
| CAM “online” en STAT | CAM ALIVE ≤ 5000 ms |
| Push STAT | 500 ms o on-change |
| Failsafe R4 | 2000 ms sin línea entrante (v2) |

## 7. Errores y bordes

| Situación | Comportamiento |
|-----------|----------------|
| R4 sin TCP | `r4=0`, mandos log `SIN R4`, motores ya parados por failsafe local |
| CAM sin TCP | `cam=0`, LED parpadeo lento, video puede seguir si el navegador alcanza la CAM |
| Orquestador reinicia | R4 y CAM reconectan; STAT vuelve a 1 cuando lleguen ALIVE |
| Segunda pestaña WS | v2: cierra anterior, `PARAR`; STAT sigue mostrando R4/CAM reales |
| Línea corrupta en TCP uplink | Descartar; no actualizar timestamp |
| ACK perdido | UI puede no mostrar confirmación; enlace sigue si hay ALIVE |

## 8. Fuera de alcance (v3)

- ACK visible obligatorio en UI (solo hint opcional).
- Reconexión automática de URL MJPEG según STAT.
- HTTPS, MQTT, múltiples operadores.
- Orquestador proxy del video.

## 9. Archivos a tocar

| Archivo | Cambio |
|---------|--------|
| `firmware/shared/commands.h` | ALIVE, CAM ALIVE, ACK, STAT |
| `tests/test_protocol.cpp` | Tests nuevos |
| `firmware/esp32-orquestador/src/main.cpp` | TCP :9001, lectura uplink, STAT WS |
| `firmware/esp32-orquestador/include/web_page.h` | UI 3 pills + parse STAT |
| `web/index.html` | Fuente UI |
| `firmware/arduino-motores/src/main.cpp` | ALIVE, ACK, matriz/LCD enlace |
| `firmware/arduino-motores/include/matrix_frames.h` | `MTX_LINK`, `MTX_NOLINK` |
| `firmware/esp32-cam/` | Proyecto nuevo + README actualizado |
| `README.md` | Puertos 9000/9001, pills, LED CAM |

## 10. Aceptación

- [ ] Tres pills en la web reflejan WS, R4 y CAM según `STAT`.
- [ ] Con R4 conectado, `r4=1` en ≤3 s; al desenchufar R4, `r4=0` en ≤3 s.
- [ ] Con CAM conectada a `:9001`, `cam=1` y LED CAM fijo; sin orquestador, parpadeo lento.
- [ ] R4 muestra `Orq ok` / icono link cuando hay `HB`; `Orq --` al perder enlace.
- [ ] Tras `FWD`, serial USB del orquestador o hint UI muestra `ACK FWD` (cuando R4 conectado).
- [ ] Mandos, slider, TXT, failsafe 2 s y HB 500 ms siguen como v2.
- [ ] `tests/test_protocol.cpp` pasa en host.

## 11. Orden de implementación sugerido

1. Protocolo compartido + tests host  
2. Orquestador (read uplink + STAT + :9001)  
3. R4 (ALIVE + ACK + feedback local)  
4. UI (pills + STAT)  
5. Firmware CAM mínimo + README  
6. README raíz + prueba en banco (3 placas)
