#pragma once

#include <stddef.h>
#include <stdio.h>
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

inline int es_alive(const char* s) {
  return s != 0 && strcmp(s, "ALIVE") == 0;
}

inline int es_cam_alive(const char* s) {
  return s != 0 && strcmp(s, "CAM ALIVE") == 0;
}

inline int es_ack(const char* s) {
  return s != 0 && strncmp(s, "ACK ", 4) == 0;
}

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

inline int formar_stat(int ws, int r4, int cam, char* buf, size_t cap) {
  if (buf == 0 || cap < 24) {
    return 0;
  }
  int n = snprintf(buf, cap, "STAT ws=%d r4=%d cam=%d", ws ? 1 : 0, r4 ? 1 : 0,
                   cam ? 1 : 0);
  return n > 0 && (size_t)n < cap;
}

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

inline int linea_uplink_r4(const char* s) {
  return es_alive(s) || es_ack(s);
}

inline int linea_uplink_cam(const char* s) {
  return es_cam_alive(s) || es_ack(s);
}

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

inline int es_lamp(const char* s) {
  int n = -1;
  return parse_lamp(s, &n);
}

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

inline int es_vid(const char* s) {
  int n = -1;
  return parse_vid(s, &n);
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
