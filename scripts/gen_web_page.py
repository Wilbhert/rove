from pathlib import Path

root = Path(__file__).resolve().parents[1]
html = (root / "web" / "index.html").read_text(encoding="utf-8")
out = root / "firmware" / "esp32-orquestador" / "include" / "web_page.h"
out.write_text(
    '#pragma once\n\nstatic const char INDEX_HTML[] PROGMEM = R"html(\n'
    + html
    + '\n)html";\n',
    encoding="utf-8",
)
print(f"wrote {out} ({len(html)} bytes)")
