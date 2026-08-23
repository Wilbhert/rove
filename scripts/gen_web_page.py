from pathlib import Path

# Este script es una fotocopiadora: lee la página web (web/index.html)
# y la mete dentro de un archivo C++ (web_page.h) para que el ESP32
# pueda servirla sin tener un disco duro.
#
# PROGMEM = "guarda esto en la memoria flash, no en la RAM".
# R"html( ... )html" es un truco de C++ para pegar el HTML tal cual,
# sin tener que escapar comillas.

root = Path(__file__).resolve().parents[1]
html = (root / "web" / "index.html").read_text(encoding="utf-8")
out = root / "firmware" / "esp32-orquestador" / "include" / "web_page.h"
out.write_text(
    "#pragma once\n\n"
    "// Autogenerado por scripts/gen_web_page.py. No edites este archivo a mano:\n"
    "// cambia web/index.html y vuelve a ejecutar el script.\n"
    "// INDEX_HTML es la página completa guardada en flash (PROGMEM).\n"
    "static const char INDEX_HTML[] PROGMEM = R\"html(\n"
    + html
    + '\n)html";\n',
    encoding="utf-8",
)
print(f"wrote {out} ({len(html)} bytes)")
