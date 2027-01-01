// Pronostico de Open-Meteo, sin clave. Tampoco usa nada de Arduino en la parte que interpreta.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "landscape.h"

// El modelo que Open-Meteo elige solo toma Montevideo como costa: comparado con los aeropuertos
// en diciembre de 2026 dio 2,8 C de menos por la tarde. ICON, en el mismo punto, casi sin desvio.
#ifndef MODELO_CLIMA
#define MODELO_CLIMA "icon_seamless"
#endif

inline std::string urlOpenMeteo(double lat, double lon) {
  char b[640];
  snprintf(b, sizeof b,
    "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
    "&current=temperature_2m,cloud_cover,pressure_msl"
    "&hourly=temperature_2m,precipitation,snowfall,cloud_cover,wind_speed_10m,wind_direction_10m"
    "&daily=sunrise,sunset&past_hours=4&forecast_hours=36&forecast_days=3"
    "&wind_speed_unit=ms&timeformat=unixtime&timezone=auto&models=" MODELO_CLIMA, lat, lon);
  return b;
}

// Busca "seccion":{ ... "clave":[1,2,null] o "clave":5 y devuelve los numeros (null = NAN)
inline std::vector<double> numerosJson(const std::string &j, const char *seccion, const char *clave) {
  std::vector<double> v;
  size_t a = j.find(std::string("\"") + seccion + "\":{");
  if (a == std::string::npos) return v;
  size_t fin = j.find('}', a);
  size_t p = j.find(std::string("\"") + clave + "\":", a);
  if (p == std::string::npos || p > fin) return v;
  const char *c = j.c_str() + p + strlen(clave) + 3;
  bool lista = *c == '[';
  if (lista) c++;
  while (*c && *c != ']' && *c != '}') {
    if (!strncmp(c, "null", 4)) { v.push_back(NAN); c += 4; }
    else { char *e; double d = strtod(c, &e); if (e == c) break; v.push_back(d); c = e; }
    if (!lista || *c != ',') break;
    c++;
  }
  return v;
}

inline bool leerOpenMeteo(const std::string &j, Pronostico &p, time_t ahora) {
  auto uno = [&](const char *k) { auto v = numerosJson(j, "current", k); return v.empty() ? NAN : v[0]; };
  auto T = numerosJson(j, "hourly", "time"), temp = numerosJson(j, "hourly", "temperature_2m"),
       pr = numerosJson(j, "hourly", "precipitation"), nv = numerosJson(j, "hourly", "snowfall"),
       nb = numerosJson(j, "hourly", "cloud_cover"), vv = numerosJson(j, "hourly", "wind_speed_10m"),
       vd = numerosJson(j, "hourly", "wind_direction_10m");
  size_t n = T.size();
  if (n < 24 || temp.size() != n || pr.size() != n || nv.size() != n || nb.size() != n || vv.size() != n || vd.size() != n) return false;
  auto o0 = [](double d) { return isnan(d) ? 0.0 : d; };

  p = Pronostico();
  p.ahora.t = ahora;
  p.ahora.temp = uno("temperature_2m");
  p.ahora.nubes = (int)o0(uno("cloud_cover"));
  double hpa = uno("pressure_msl");
  p.ahora.presion = isnan(hpa) ? 1013 : hpa;
  if (isnan(p.ahora.temp)) return false;

  for (size_t i = 0; i < n; i++) {
    // Nieve viene en cm: 7 cm equivalen a 10 mm de agua. La precipitacion la incluye.
    auto sumar = [&](Clima &c, size_t k) {
      double mmNieve = o0(nv[k]) / 0.7;
      c.nieve += mmNieve;
      c.lluvia += std::max(0.0, o0(pr[k]) - mmNieve);
    };
    // La precipitacion de las 15:00 es lo caido de 14 a 15: la hora en curso es la siguiente
    if (T[i] > ahora && T[i] - 3600 <= ahora) sumar(p.ahora, i);
    // Un punto cada 3 h (0, 3, 6... UTC, que en Uruguay caen igual), con lo caido en las 3 previas
    if (i < 2 || (long)T[i] % (3 * 3600) || isnan(temp[i])) continue;
    Clima c;
    c.t = (time_t)T[i];
    c.temp = temp[i];
    c.nubes = (int)o0(nb[i]);
    c.viento = o0(vv[i]);
    c.vientoDir = o0(vd[i]);
    for (size_t k = i - 2; k <= i; k++) sumar(c, k);
    p.f.push_back(c);
  }
  for (double d : numerosJson(j, "daily", "sunrise")) if (!isnan(d)) p.amanecer.push_back((time_t)d);
  for (double d : numerosJson(j, "daily", "sunset")) if (!isnan(d)) p.atardecer.push_back((time_t)d);
  return p.get(ahora) != nullptr;
}
