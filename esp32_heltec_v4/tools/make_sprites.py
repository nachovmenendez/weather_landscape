"""Convierte p_weather/sprite/*.png y font5x8.bin en sprites.h (2 bits por pixel).
Uso, desde la raiz del repo:  python esp32_heltec_v4/tools/make_sprites.py"""
import glob, os
from PIL import Image

OUT = "esp32_heltec_v4/weather_landscape_v4/sprites.h"
o = ["// Generado por tools/make_sprites.py. No editar a mano.",
     "// 2 bits por pixel: 0 = transparente, 1 = negro, 2 = blanco",
     "#pragma once", "#include <stdint.h>", "",
     "struct Sprite { const char *nombre; uint8_t indice, w, h; const uint8_t *px; };", ""]
tabla = []
for f in sorted(glob.glob("p_weather/sprite/*.png")):
    base = os.path.basename(f)[:-4]
    nombre, idx = base.rsplit("_", 1)
    img = Image.open(f); pal = img.getpalette(); w, h = img.size
    datos = bytearray((w * h + 3) // 4)
    for y in range(h):
        for x in range(w):
            c = img.getpixel((x, y)); r, g, b = pal[c*3:c*3+3]
            v = 1 if max(r, g, b) < 20 else 2 if min(r, g, b) > 235 else 0
            k = y * w + x
            datos[k >> 2] |= v << ((k & 3) * 2)
    o.append("static const uint8_t px_%s[] = {%s};" % (base, ",".join(map(str, datos))))
    tabla.append('  {"%s", %d, %d, %d, px_%s},' % (nombre, int(idx), w, h, base))
o += ["", "static const Sprite SPRITES[] = {"] + tabla + ["};",
      "static const int N_SPRITES = sizeof(SPRITES) / sizeof(SPRITES[0]);", ""]
fuente = open("esp32/board/font5x8.bin", "rb").read()[2:]
o += ["// Fuente 5x8 del repo original, ASCII 32..126, una columna por byte",
      "static const uint8_t FUENTE[] = {%s};" % ",".join(map(str, fuente[32*5:127*5])), ""]
open(OUT, "w").write("\n".join(o))
print("OK", OUT, len(tabla), "sprites")
