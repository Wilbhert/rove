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
