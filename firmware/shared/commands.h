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
