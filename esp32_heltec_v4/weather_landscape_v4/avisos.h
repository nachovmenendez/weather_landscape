// Pantallas que no son el paisaje: aviso de falla y QR para configurar el WiFi.
// No usa nada de Arduino, asi se puede probar en la compu.
#pragma once
#include <string>
#include "landscape.h"
#include "qrcodegen.h"

inline void centrado(Paisaje &g, const char *s, int y, int e = 1) {
  g.texto(s, (g.m.w - ((int)strlen(s) * 6 - 1) * e) / 2, y, e);
}

inline void dibujarFalla(Paisaje &g, const char *motivo) {
  g.limpiar();
  g.sprite("house", 0, 164, 80);
  centrado(g, "Sin datos del clima", 98, 2);
  centrado(g, motivo, 126);
  centrado(g, "Sigo intentando cada 5 minutos", 140);
  centrado(g, "Para cambiar el WiFi, mantene apretado", 176);
  centrado(g, "el boton PRG durante 3 segundos", 188);
}

inline bool dibujarQR(Paisaje &g, const char *s, int x, int y, int lado) {
  static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(6)], tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(6)];
  if (!qrcodegen_encodeText(s, tmp, qr, qrcodegen_Ecc_MEDIUM, 1, 6, qrcodegen_Mask_AUTO, true)) return false;
  int n = qrcodegen_getSize(qr), e = lado / n, margen = (lado - n * e) / 2;
  for (int j = 0; j < n * e; j++)
    for (int i = 0; i < n * e; i++)
      if (qrcodegen_getModule(qr, i / e, j / e)) g.punto(x + margen + i, y + margen + j);
  return true;
}

inline void dibujarPortal(Paisaje &g, const char *red, const char *clave, const char *nota) {
  g.limpiar();
  centrado(g, "Conectame al WiFi", 14, 2);
  if (nota) centrado(g, nota, 36);
  dibujarQR(g, (std::string("WIFI:T:WPA;S:") + red + ";P:" + clave + ";;").c_str(), 14, 50, 150);
  g.texto("1 Escanea el", 190, 62, 2);
  g.texto("  codigo", 190, 80, 2);
  g.texto("2 Elegi tu", 190, 108, 2);
  g.texto("  red y pone", 190, 126, 2);
  g.texto("  la clave", 190, 144, 2);
  g.texto("Si no se abre la pagina,", 190, 172);
  g.texto("entra a 192.168.4.1", 190, 184);
  centrado(g, (std::string("Sin QR:  red ") + red + "   clave " + clave).c_str(), 218);
}
