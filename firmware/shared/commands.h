#pragma once

#include <stddef.h>
#include <stdio.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Diccionario de palabras que se mandan entre la web, el ESP32 orquestador,
// el Arduino de motores y la cámara.
//
// Imagina un walkie-talkie: todos tienen que decir exactamente las mismas
// palabras ("PARAR", "FWD", "LAMP 1"...) o el otro no entiende.
// Este archivo es esa lista de palabras y las funciones que las revisan.
// ---------------------------------------------------------------------------

// ¿Esta palabra es un mando de movimiento o de encendido?
// Solo acepta: INICIAR, PARAR, FWD, BACK, LEFT, RIGHT.
// Si alguien manda "fwd" en minúsculas o "corre", aquí se rechaza.
inline int comando_permitido(const char* s) {
  if (s == 0) {
    return 0;
  }
  return strcmp(s, "INICIAR") == 0 || strcmp(s, "PARAR") == 0 ||
         strcmp(s, "FWD") == 0 || strcmp(s, "BACK") == 0 ||
         strcmp(s, "LEFT") == 0 || strcmp(s, "RIGHT") == 0;
}

// "HB" = heartbeat (latido). El orquestador lo manda para decir:
// "sigo vivo, no me apagues los motores".
inline int es_hb(const char* s) {
  return s != 0 && strcmp(s, "HB") == 0;
}

// "ALIVE" es el latido del Arduino R4 hacia el orquestador:
// "los motores siguen conectados".
inline int es_alive(const char* s) {
  return s != 0 && strcmp(s, "ALIVE") == 0;
}

// Igual que ALIVE, pero lo manda la cámara: "CAM ALIVE".
inline int es_cam_alive(const char* s) {
  return s != 0 && strcmp(s, "CAM ALIVE") == 0;
}

// Un ACK es un "recibido, entendido". Empieza siempre por "ACK ".
inline int es_ack(const char* s) {
  return s != 0 && strncmp(s, "ACK ", 4) == 0;
}

// Recorta el "ACK " y deja solo lo que se confirmó (por ejemplo "FWD").
// out es el cajón donde se copia ese texto. cap es el tamaño del cajón.
// Devuelve 1 si pudo copiarlo, 0 si el mensaje estaba mal.
inline int parse_ack(const char* s, char* out, size_t cap) {
  if (s == 0 || out == 0 || cap == 0 || strncmp(s, "ACK ", 4) != 0) {
    return 0;
  }
  const char* p = s + 4;
  if (*p == 0) {
    return 0;
  }
  size_t n = strlen(p);
  if (n + 1 > cap) {
    n = cap - 1;
  }
  memcpy(out, p, n);
  out[n] = 0;
  return 1;
}

// Arma el mensaje de estado que ve la web:
// "STAT ws=1 r4=0 cam=1"  (1 = encendido/conectado, 0 = no).
// ws = navegador, r4 = Arduino de motores, cam = cámara.
inline int formar_stat(int ws, int r4, int cam, char* buf, size_t cap) {
  if (buf == 0 || cap < 24) {
    return 0;
  }
  int n = snprintf(buf, cap, "STAT ws=%d r4=%d cam=%d", ws ? 1 : 0, r4 ? 1 : 0,
                   cam ? 1 : 0);
  return n > 0 && (size_t)n < cap;
}

// Lo contrario de formar_stat: lee "STAT ws=1 r4=0 cam=1"
// y guarda cada número en las variables ws, r4 y cam.
inline int parse_stat(const char* s, int* ws, int* r4, int* cam) {
  if (s == 0 || ws == 0 || r4 == 0 || cam == 0) {
    return 0;
  }
  if (strncmp(s, "STAT ws=", 8) != 0) {
    return 0;
  }
  int a = 0;
  int b = 0;
  int c = 0;
  if (sscanf(s + 8, "%d r4=%d cam=%d", &a, &b, &c) != 3) {
    return 0;
  }
  *ws = a != 0;
  *r4 = b != 0;
  *cam = c != 0;
  return 1;
}

// ¿Esta línea la mandó el Arduino hacia arriba (al orquestador)?
// Solo se espera un latido ALIVE o un ACK.
inline int linea_uplink_r4(const char* s) {
  return es_alive(s) || es_ack(s);
}

// ¿Esta línea la mandó la cámara hacia arriba? CAM ALIVE o ACK.
inline int linea_uplink_cam(const char* s) {
  return es_cam_alive(s) || es_ack(s);
}

// Lee "LAMP 0" o "LAMP 1" (apagar / encender el flash de la cámara).
// Si el número no es 0 ni 1, se rechaza.
inline int parse_lamp(const char* s, int* out) {
  if (s == 0 || out == 0) {
    return 0;
  }
  if (strncmp(s, "LAMP ", 5) != 0) {
    return 0;
  }
  const char* p = s + 5;
  if (strcmp(p, "0") == 0) {
    *out = 0;
    return 1;
  }
  if (strcmp(p, "1") == 0) {
    *out = 1;
    return 1;
  }
  return 0;
}

// Atajo: ¿parece un comando LAMP válido? No nos importa el 0 o el 1.
inline int es_lamp(const char* s) {
  int n = -1;
  return parse_lamp(s, &n);
}

// Lee "VID 0" o "VID 1" (apagar / encender el envío de video).
inline int parse_vid(const char* s, int* out) {
  if (s == 0 || out == 0) {
    return 0;
  }
  if (strncmp(s, "VID ", 4) != 0) {
    return 0;
  }
  const char* p = s + 4;
  if (strcmp(p, "0") == 0) {
    *out = 0;
    return 1;
  }
  if (strcmp(p, "1") == 0) {
    *out = 1;
    return 1;
  }
  return 0;
}

// Atajo: ¿parece un comando VID válido?
inline int es_vid(const char* s) {
  int n = -1;
  return parse_vid(s, &n);
}

// ¿Este texto usa solo letras "seguras" de teclado inglés (ASCII 32-126)?
// Así evitamos tildes, emojis o caracteres raros que el LCD no pinta bien.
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

// Lee "SPD 50" y saca el número de velocidad (0 a 100).
// No acepta decimales, signos ni números mayores de 100.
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

// Saca el texto que va al LCD. Ejemplos:
//   "TXT"        -> cadena vacía (borrar pantalla)
//   "TXT hola"   -> "hola"
// Si hay tildes o el texto es demasiado raro, falla.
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

// ¿Esta línea la puede mandar la web al orquestador?
// Acepta mandos, velocidad, texto LCD, flash y video.
// Rechaza latidos, ACK y STAT (esos van en el otro sentido).
inline int linea_desde_ws(const char* s) {
  int spd;
  int lamp = 0;
  char buf[33];
  int ws = 0;
  int r4 = 0;
  int cam = 0;
  if (s == 0) {
    return 0;
  }
  if (es_hb(s) || es_alive(s) || es_cam_alive(s) || es_ack(s)) {
    return 0;
  }
  if (strncmp(s, "STAT ", 5) == 0 || parse_stat(s, &ws, &r4, &cam)) {
    return 0;
  }
  if (comando_permitido(s)) {
    return 1;
  }
  if (parse_spd(s, &spd)) {
    return 1;
  }
  if (extraer_txt(s, buf, sizeof(buf))) {
    return 1;
  }
  if (parse_lamp(s, &lamp)) {
    return 1;
  }
  if (parse_vid(s, &lamp)) {
    return 1;
  }
  return 0;
}

// El LCD tiene 2 filas de 16 letras. Esta función parte un texto largo:
// primeras 16 letras arriba, las siguientes 16 abajo.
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
