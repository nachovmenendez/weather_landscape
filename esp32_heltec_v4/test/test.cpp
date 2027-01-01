// Lee JSON de Open-Meteo por stdin y escribe un PBM. test ahora semilla [orig]
#include <cstdio>
#include <iterator>
#include <iostream>
#include "../weather_landscape_v4/openmeteo.h"
#include "../weather_landscape_v4/config.h"
static uint32_t s;
static double azar() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; }
int main(int c, char **v) {
  setenv("TZ", ZONA_HORARIA, 1); tzset();
  time_t t = atol(v[1]); s = atoi(v[2]);
  std::string j((std::istreambuf_iterator<char>(std::cin)), {});
  Pronostico p;
  if (!leerOpenMeteo(j, p, t)) { fprintf(stderr, "JSON invalido\n"); return 1; }
  Medidas m;
  if (c > 3) { m.w = 296; m.h = 128; m.yBase = 65; m.alto = 50; m.paso = 44; m.gradosPorPixel = 0.5; m.yNubes = 40; m.desnivelNubes = 0; m.ySol = 33; m.subirLlano = 0; m.escalaNumeros = 1; }
  for (auto &f : p.f) fprintf(stderr, "%ld %.2f %d %.3f %.3f %.2f %.0f\n", (long)f.t, f.temp, f.nubes, f.lluvia, f.nieve, f.viento, f.vientoDir);
  static uint8_t fb[360 * 240 / 8];
  Paisaje g(fb, azar, m); g.limpiar(); g.dibujar(p, t, FESTEJOS, N_FESTEJOS);
  printf("P4\n%d %d\n", m.w, m.h);
  for (int i = 0; i < (m.w + 7) / 8 * m.h; i++) putchar((uint8_t)~fb[i]);
}
