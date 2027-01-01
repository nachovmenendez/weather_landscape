// Port a C++ de p_weather/draw_weather.py y p_weather/sprites.py (lds133, MIT).
// No usa nada de Arduino: se compila tambien en la compu para probarlo (ver test/).
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <vector>
#include "sprites.h"

// ---------- Datos que necesita el dibujo ----------
struct Clima {            // equivale a WeatherInfo: un punto cada 3 horas
  time_t t = 0;
  double temp = 0;        // C
  int nubes = 0;          // %
  double lluvia = 0;      // mm en 3 h
  double nieve = 0;       // mm en 3 h
  double viento = 0;      // m/s
  double vientoDir = 0;   // grados, de donde viene
  double presion = 1013;  // hPa, solo se usa la actual
};

struct Pronostico {
  Clima ahora;
  std::vector<Clima> f;                  // ordenado por t
  std::vector<time_t> amanecer, atardecer;
  const Clima *get(time_t t) const {
    for (auto &c : f) if (c.t > t) return &c;
    return nullptr;
  }
};

struct Festejo { int dia, mes, hora; const char *sprite; int indice, x, y, duraHoras; };

// ---------- Medidas del paisaje ----------
struct Medidas {
  int w = 360, h = 240;
  int yBase = 120;              // DRAWOFFSET: altura minima del horizonte mas caliente
  int alto = 100;               // DRAW_YSTEP: pixeles de relieve disponibles
  int xCasa = 32;               // DRAW_XSTART
  int paso = 41;                // DRAW_XSTEP: 3 horas. 32 + 8*41 = 360 -> 24 h justas
  int plano = 10;               // DRAW_XFLAT
  double gradosPorPixel = 0.2;  // 5 px por grado (el original usa 2)
  int yNubes = 70;              // base de las nubes
  int desnivelNubes = 24;       // cuanto puede subir cada nube (el original: 0)
  int ySol = 52;                // base del sol y la luna
  double subirLlano = 0.4;      // si la temperatura varia poco, cuanto del hueco se sube (0..1)
  int escalaNumeros = 2;        // el original usa 1, con digitos de 3x5
  double presionMin = 980, presionMax = 1030;
};

typedef double (*Azar)();       // devuelve [0, 1)

class Paisaje {
 public:
  Medidas m;
  uint8_t *fb;                  // 1 bit por pixel, 1 = blanco, filas de (w+7)/8 bytes
  Azar azar;
  Paisaje(uint8_t *buf, Azar a, Medidas med = Medidas()) : m(med), fb(buf), azar(a) {}

  void limpiar() { memset(fb, 0xFF, (m.w + 7) / 8 * m.h); }

  void punto(int x, int y, bool negro = true) {
    if (x < 0 || y < 0 || x >= m.w || y >= m.h) return;
    uint8_t &b = fb[y * ((m.w + 7) / 8) + x / 8], k = 0x80 >> (x & 7);
    if (negro) b &= ~k; else b |= k;
  }

  // (x, y) es la esquina inferior izquierda, como en el original. Devuelve el ancho.
  int sprite(const char *nombre, int indice, int x, int y, bool espejo = false, int escala = 1) {
    if (x < 0 || y < 0) return 0;
    for (int i = 0; i < N_SPRITES; i++) {
      const Sprite &s = SPRITES[i];
      if (s.indice != indice || strcmp(s.nombre, nombre)) continue;
      for (int sy = 0; sy < s.h * escala; sy++)
        for (int sx = 0; sx < s.w * escala; sx++) {
          int k = (sy / escala) * s.w + (espejo ? s.w - 1 - sx / escala : sx / escala);
          int v = (s.px[k >> 2] >> ((k & 3) * 2)) & 3;
          if (v) punto(x + sx, y - s.h * escala + sy, v == 1);
        }
      return s.w * escala;
    }
    return 0;
  }

  void texto(const char *s, int x, int y, int e = 1) {   // (x, y) = arriba a la izquierda
    for (; *s; s++, x += 6 * e) {
      int c = (uint8_t)*s;
      if (c < 32 || c > 126) c = '?';
      for (int i = 0; i < 5 * e; i++)
        for (int j = 0; j < 8 * e; j++)
          if (FUENTE[(c - 32) * 5 + i / e] >> (j / e) & 1) punto(x + i, y + j);
    }
  }

  void dibujar(const Pronostico &p, time_t t, const Festejo *fest = nullptr, int nFest = 0) {
    const int P3H = 3 * 3600;
    const int n = (m.w - m.xCasa) / m.paso;          // columnas visibles de 3 h
    const int NADA = -999999;

    // Rango de temperaturas de lo que se ve. Incluye la actual, para que la casa no se salga.
    double tmin = 999, tmax = -999;
    for (int i = 0; i < n; i++)
      if (const Clima *c = p.get(t + i * P3H)) { tmin = std::min(tmin, c->temp); tmax = std::max(tmax, c->temp); }
    if (tmin > tmax) tmin = tmax = p.ahora.temp;
    double piso = std::min(tmin, p.ahora.temp), techo = std::max(tmax, p.ahora.temp);
    double gpp = std::max(m.gradosPorPixel, (techo - piso) / m.alto);
    const int yPiso = m.yBase + m.alto - (int)(m.subirLlano * (m.alto - (techo - piso) / gpp));
    auto aY = [&](double temp) { return yPiso - (int)((temp - piso) / gpp); };

    // Casa y tiempo actual
    std::vector<int> linea(m.w + m.paso * 2, 0);
    int yAnt = aY(p.ahora.temp);
    for (int i = 0; i < m.xCasa; i++) linea[i] = yAnt;
    sprite("house", 0, 0, yAnt);
    double ang = (p.ahora.presion - m.presionMin) / (m.presionMax - m.presionMin) * 85 + 5;
    humo(21, m.h - yAnt + 23, std::min(90.0, std::max(0.0, ang)));
    numero(p.ahora.temp, 8, yAnt);
    nubes(p.ahora.nubes, 0, m.xCasa);
    lluvia(p.ahora.lluvia, 0, m.xCasa, linea);
    nieve(p.ahora.nieve, 0, m.xCasa, linea);

    // Linea del terreno: la curva de temperatura
    int x = m.xCasa, tramo = (m.paso - m.plano) / 2;
    for (int i = 0; i <= n; i++) {
      const Clima *c = p.get(t + i * P3H);
      if (!c) break;
      int y = aY(c->temp);
      for (int k = 0; k < tramo; k++) linea[x + k] = bezier((double)k / tramo, yAnt, y);
      for (int k = 0; k < m.plano; k++) linea[x + tramo + k] = y;
      x += tramo + m.plano;
      tramo = m.paso - m.plano;
      yAnt = y;
    }
    for (size_t k = x; k < linea.size(); k++) linea[k] = yAnt;
    std::vector<int> libre = linea;                  // donde todavia puede crecer un arbol
    for (int i = 0; i < m.xCasa; i++) libre[i] = NADA;

    // Marcas de tiempo: amanecer, atardecer, mediodia y medianoche
    for (int i = 0; i <= n; i++) {
      time_t t0 = t + i * P3H;
      int xc = m.xCasa + i * m.paso;
      auto cae = [&](time_t e) { return t0 <= e && e < t0 + P3H; };
      auto aX = [&](time_t e) { return xc + (int)((e - t0) / ((double)P3H / m.paso)) - m.paso / 2; };
      for (time_t e : p.amanecer) if (cae(e)) sprite("sun", 0, aX(e), m.ySol);
      for (time_t e : p.atardecer) if (cae(e)) sprite("moon", 0, aX(e), m.ySol);
      struct tm d; localtime_r(&t0, &d);
      d.tm_min = d.tm_sec = 0; d.tm_isdst = -1;
      struct tm md = d; md.tm_hour = 12;
      struct tm mn = d; mn.tm_hour = 0; mn.tm_mday++;
      time_t flores[2] = {mktime(&mn), mktime(&md)};
      for (int k = 0; k < 2; k++)
        if (cae(flores[k])) {
          int fx = aX(flores[k]);
          sprite("flower", k, fx, libre[fx] + 1);
          for (int q = fx - 10; q < fx + 15; q++) if (q >= 0 && q < (int)libre.size()) libre[q] = NADA;
        }
    }

    // Festejos
    time_t fin = t + (time_t)P3H * (n + 1);
    struct tm hoy; localtime_r(&t, &hoy);
    for (int i = 0; i < nFest; i++)
      for (int anio = 0; anio < 2; anio++) {         // tambien los del 1 de enero vistos el 31
        struct tm d = {};
        d.tm_year = hoy.tm_year + anio; d.tm_mon = fest[i].mes - 1; d.tm_mday = fest[i].dia;
        d.tm_hour = fest[i].hora; d.tm_isdst = -1;
        time_t a = mktime(&d);
        if (a > fin || a + fest[i].duraHoras * 3600 < t) continue;
        int fx = (int)((a - t) / ((double)P3H / m.paso)) + fest[i].x;
        sprite(fest[i].sprite, fest[i].indice, std::max(0, fx), fest[i].y);
      }

    // Arboles (viento), nubes, lluvia y nieve de cada tramo
    bool minListo = false, maxListo = false;
    const int nt = (m.paso - m.plano) / 2;
    for (int i = 0; i <= n; i++) {
      time_t t0 = t + i * P3H;
      const Clima *c = p.get(t0);
      if (!c) break;
      int xc = m.xCasa + i * m.paso;
      int ix = xc + (int)((c->t - t0) / ((double)P3H / m.paso)) - m.paso / 2;
      if (i < n && !minListo && c->temp == tmin) { numero(c->temp, xc + nt, linea[xc + nt]); minListo = true; }
      if (i < n && !maxListo && c->temp == tmax) { numero(c->temp, xc + nt, linea[xc + nt]); maxListo = true; }
      viento(c->viento, c->vientoDir, ix, libre);
      nubes(c->nubes, ix, m.paso);
      lluvia(c->lluvia, ix, m.paso, linea);
      nieve(c->nieve, ix, m.paso, linea);
    }
    for (int i = 0; i < m.w; i++) punto(i, linea[i]);
  }

 private:
  int entero(int n) { return (int)(azar() * n); }
  template <class T> void mezclar(std::vector<T> &v) {
    for (int i = (int)v.size() - 1; i > 0; i--) std::swap(v[i], v[entero(i + 1)]);
  }

  static int bezier(double t, double a, double b) {
    double u = 1 - t;
    return (int)(u * (u * (u * a + t * a) + t * (u * a + t * b)) + t * (u * (u * a + t * b) + t * (u * b + t * b)));
  }

  void numero(double v, int x, int y) {               // con signo y dos digitos, bajo la linea
    const int e = m.escalaNumeros;
    y += 5 + 5 * e;
    int k = (int)nearbyint(v);
    x += sprite("digit", k < 0 ? 11 : 10, x, y, false, e) + e;
    k = abs(k);
    int d[2] = {k / 10 % 10, k % 10};
    for (int i = 0; i < 2; i++) {
      if (d[i] == 1) x -= e;
      x += sprite("digit", d[i], x, y, false, e);
      if (d[i] != 1) x += e;
    }
  }

  void nubes(int pct, int x, int ancho) {
    static const struct { int hasta; int8_t n[6]; } T[] = {
      {2, {0}}, {5, {2}}, {10, {3, 2}}, {20, {5, 3, 2}}, {30, {10, 5}}, {40, {10, 10}},
      {50, {10, 10, 5}}, {60, {30, 5}}, {70, {30, 10}}, {80, {30, 10, 5, 5}},
      {90, {30, 10, 10}}, {1000, {50, 30, 10, 10, 5}}};
    for (auto &fila : T)
      if (pct < fila.hasta) {
        for (int i = 0; i < 6 && fila.n[i]; i++) {
          int nx = x + entero(ancho);
          int ny = m.yNubes - (m.desnivelNubes ? entero(m.desnivelNubes) : 0);
          sprite("cloud", fila.n[i], nx, ny);
        }
        return;
      }
  }

  void lluvia(double mm, int x0, int ancho, const std::vector<int> &linea) {
    gotas(1.0 - (mm / 5.0) / 20, x0, ancho, linea, true);
  }
  void nieve(double mm, int x0, int ancho, const std::vector<int> &linea) {
    gotas(1.0 - (mm / 5.0) / 10, x0, ancho, linea, false);
  }
  void gotas(double r, int x0, int ancho, const std::vector<int> &linea, bool larga) {
    for (int x = x0; x < x0 + ancho && x < m.w; x++)
      for (int y = m.yNubes + 1; y < linea[x] && y < m.h; y += 2)
        if (azar() > r) { punto(x, y); if (larga) punto(x, y - 1); }
  }

  void viento(double vel, double dir, int x, const std::vector<int> &libre) {
    static const char *NOMBRE[4] = {"pine", "east", "palm", "tree"};   // N, E, S, O
    static const int CUANTOS[7] = {4, 3, 3, 2, 2, 1, 1};
    std::vector<const char *> tipos;
    for (int i = 0; i < 4; i++) {
      double d = fabs(dir - i * 90);
      if (d > 180) d = 360 - d;
      int k = (int)(d / 11.25);
      if (k < 7) tipos.insert(tipos.end(), CUANTOS[k], NOMBRE[i]);
    }
    mezclar(tipos);
    std::vector<int> tam;
    if (vel <= 0.4) tam = {};
    else if (vel <= 0.7) tam = {0};
    else if (vel <= 1.7) tam = {1, 0, 0};
    else if (vel <= 3.3) tam = {1, 1, 0, 0};
    else if (vel <= 5.2) tam = {1, 2, 0, 0};
    else if (vel <= 7.4) tam = {1, 2, 2, 0};
    else if (vel <= 9.8) tam = {1, 2, 3, 0};
    else if (vel <= 12.4) tam = {2, 2, 3, 0};
    else tam = {3, 3, 3, 3};
    mezclar(tam);
    for (size_t j = 0; j < tam.size() && j < tipos.size(); j++, x += 9) {
      int xx = x + entero(3) - 1;
      bool espejo = azar() < 0.5;
      int pie = xx + 5;
      if (pie >= (int)libre.size()) break;
      if (espejo) xx -= 16;
      if (pie >= 0) sprite(tipos[j], tam[j], xx, libre[pie] + 1, espejo);
    }
  }

  void humo(int x0, int y0, double grados) {          // mas vertical = presion mas alta
    const double a = M_PI * grados / 180, R = 30, LARGO = 60;
    const double k = R * sin(a) / sqrt(R * cos(a));
    int yp = 0;
    for (int x = 0; x < m.w; x++) {
      int y = (int)std::min(k * sqrt((double)x), (double)m.h);
      int yi = yp;
      while (true) {
        double rr = sqrt((double)(x * x + yi * yi)) / LARGO;
        bool fuera = rr > 1;
        if (azar() * 1.3 > rr) {
          int dx = 0, dy = 0;
          if (azar() * 1.2 < rr) { dx = entero(3) - 1; dy = entero(3) - 1; }
          punto(x0 + x + dx, m.h - (y0 + yi) + dy);
        }
        if (fuera) return;
        if (++yi >= y) { yp = y; break; }
      }
    }
  }
};
