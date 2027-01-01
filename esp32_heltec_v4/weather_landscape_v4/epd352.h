// Waveshare 3.52" B/N (360x240) con el e-Paper Driver HAT.
// Secuencia de arranque y tablas LUT del ejemplo oficial de Waveshare (EPD_3in52.c).
#pragma once
#include <Arduino.h>
#include <SPI.h>

#define EPD_MOSI 42  // DIN,  azul
#define EPD_SCK  41  // CLK,  amarillo
#define EPD_CS   40  //       naranja
#define EPD_DC   39  //       verde
#define EPD_RST  38  //       blanco
#define EPD_BUSY 4   //       violeta. LOW = ocupada
#define EPD_PWR  6   //       marron. HIGH = encendida

class Pantalla {
 public:
  void begin() {
    pinMode(EPD_BUSY, INPUT_PULLUP);
    pinMode(EPD_RST, OUTPUT);
    pinMode(EPD_DC, OUTPUT);
    pinMode(EPD_CS, OUTPUT);  digitalWrite(EPD_CS, HIGH);
    pinMode(EPD_PWR, OUTPUT); digitalWrite(EPD_PWR, HIGH);
    delay(100);
    spi.begin(EPD_SCK, -1, EPD_MOSI, -1);
  }

  // fb apaisado de 360x240, 1 = blanco. Limpia, dibuja y deja la pantalla dormida.
  void mostrar(const uint8_t *fb) {
    spi.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
    despertar();
    cmd(0x13);
    for (int i = 0; i < 240 * 360 / 8; i++) dato(0xFF);
    refrescar();
    cmd(0x50); dato(0x17);
    cmd(0x13);
    for (int py = 0; py < 360; py++)          // el panel es 240x360: se gira al mandarlo
      for (int bx = 0; bx < 30; bx++) {
        uint8_t b = 0;
        int x = 359 - py;
        for (int k = 0; k < 8; k++) b = b << 1 | (fb[(bx * 8 + k) * 45 + x / 8] >> (7 - x % 8) & 1);
        dato(b);
      }
    refrescar();
    cmd(0x07); dato(0xA5);                    // dormir: la imagen queda fija
    spi.endTransaction();
  }

 private:
  SPIClass spi{HSPI};
  bool par = false;

  void enviar(bool esDato, uint8_t b) {
    digitalWrite(EPD_DC, esDato);
    digitalWrite(EPD_CS, LOW);
    spi.transfer(b);
    digitalWrite(EPD_CS, HIGH);
  }
  void cmd(uint8_t c) { enviar(false, c); }
  void dato(uint8_t d) { enviar(true, d); }

  void despertar() {
    par = false;
    digitalWrite(EPD_RST, HIGH); delay(200);
    digitalWrite(EPD_RST, LOW);  delay(2);
    digitalWrite(EPD_RST, HIGH); delay(200);
    cmd(0x00); dato(0xFF); dato(0x01);
    cmd(0x01); dato(0x03); dato(0x10); dato(0x3F); dato(0x3F); dato(0x03);
    cmd(0x06); dato(0x37); dato(0x3D); dato(0x3D);
    cmd(0x60); dato(0x22);
    cmd(0x82); dato(0x07);
    cmd(0x30); dato(0x09);
    cmd(0xE3); dato(0x88);
    cmd(0x61); dato(0xF0); dato(0x01); dato(0x68);
    cmd(0x50); dato(0xB7);
  }

  void lut(uint8_t reg, const uint8_t *t, int n) {   // solo los primeros 7 bytes no son cero
    cmd(reg);
    for (int i = 0; i < n; i++) dato(i < 7 ? t[i] : 0);
  }

  void refrescar() {
    static const uint8_t R20[7] = {0x01, 0x0f, 0x0f, 0x0f, 0x01, 0x01, 0x01};
    static const uint8_t R21[7] = {0x01, 0x4f, 0x8f, 0x0f, 0x01, 0x01, 0x01};
    static const uint8_t R22[7] = {0x01, 0x0f, 0x8f, 0x0f, 0x01, 0x01, 0x01};
    static const uint8_t R23[7] = {0x01, 0x4f, 0x8f, 0x4f, 0x01, 0x01, 0x01};
    static const uint8_t R24[7] = {0x01, 0x0f, 0x8f, 0x4f, 0x01, 0x01, 0x01};
    lut(0x20, R20, 56);
    lut(0x21, R21, 42);
    lut(0x24, R24, 42);
    lut(0x22, par ? R23 : R22, 56);
    lut(0x23, par ? R22 : R23, 42);
    par = !par;
    cmd(0x17); dato(0xA5);
    // BUSY se libera antes de tiempo en este panel: confiar solo en ella corta el refresco.
    // 5 s fijos es lo que se probo que anda.
    delay(5000);
    for (uint32_t t0 = millis(); !digitalRead(EPD_BUSY) && millis() - t0 < 10000;) delay(10);
  }
};
