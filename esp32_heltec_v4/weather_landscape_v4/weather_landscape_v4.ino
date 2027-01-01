// Weather Landscape autonomo: Heltec WiFi LoRa 32 V4 + e-Paper Waveshare 3.52".
// Basado en https://github.com/lds133/weather_landscape (MIT). Clima: open-meteo.com
//
// Arduino IDE: placa "ESP32S3 Dev Module", USB CDC On Boot: Enabled,
// Partition Scheme: Huge APP. No hace falta instalar librerias.
// WiFi: la primera vez muestra un QR para configurarlo desde el celular.
// Para cambiarlo, mantener PRG apretado 3 segundos.
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "config.h"
#include "openmeteo.h"
#include "epd352.h"
#include "avisos.h"
#include "wifi_config.h"
#if __has_include("secrets.h")     // opcional, para no usar el QR mientras se programa
#include "secrets.h"
#endif

#define BOTON_PRG 0

static uint8_t fb[360 * 240 / 8];
static Pantalla pantalla;
static double azar() { return (esp_random() >> 8) / 16777216.0; }
static Paisaje paisaje(fb, azar);

static uint32_t ultimoOk = 0;      // millis del ultimo dibujo bueno
static bool huboDibujo = false, avisado = false;
static Red red;

// Devuelve nullptr si salio bien, o el motivo de la falla
static const char *traerClima(Pronostico &p, time_t &ahora) {
  if (!conectar(red)) return "No pude conectar al WiFi";

  configTzTime(ZONA_HORARIA, "pool.ntp.org", "time.google.com");
  for (uint32_t t0 = millis(); (ahora = time(nullptr)) < 1750000000; delay(100))
    if (millis() - t0 > 20000) return "No pude obtener la hora";

  WiFiClientSecure tls;
  tls.setInsecure();               // solo se leen datos publicos, no se manda nada privado
  HTTPClient http;
  http.setTimeout(15000);
  if (!http.begin(tls, urlOpenMeteo(LATITUD, LONGITUD).c_str())) return "No pude pedir el clima";
  int codigo = http.GET();
  Serial.printf("Open-Meteo: HTTP %d\n", codigo);
  if (codigo != 200) return "Open-Meteo no responde";
  std::string json = http.getString().c_str();
  http.end();
  return leerOpenMeteo(json, p, ahora) ? nullptr : "No entendi el pronostico";
}

// Muestra el QR hasta tener una red que funcione. Si ya habia una, a los 10 minutos vuelve a esa.
static void configurarWifi() {
  const char *nota = nullptr;
  Red nueva;
  while (portalWifi(nueva, [&](const char *ap, const char *clave) {
           dibujarPortal(paisaje, ap, clave, nota);
           pantalla.mostrar(fb);
         }, red.nombre.length() ? 600000 : 0)) {
    if (conectar(nueva)) { red = nueva; guardarRed(red); break; }
    nota = "No pude entrar a esa red. Revisa la clave.";
  }
  huboDibujo = avisado = false;    // en pantalla quedo el QR: hay que volver a dibujar
}

// Espera atendiendo el boton. Devuelve true si lo mantuvieron apretado 3 segundos
static bool esperar(uint32_t ms) {
  for (uint32_t t0 = millis(), suelto = t0; millis() - t0 < ms; delay(20)) {
    if (digitalRead(BOTON_PRG)) suelto = millis();
    if (millis() - suelto > 3000) return true;
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(BOTON_PRG, INPUT_PULLUP);
  pantalla.begin();
  red = leerRed();
#ifdef WIFI_NOMBRE
  if (red.nombre.isEmpty() && strcmp(WIFI_NOMBRE, "TU_WIFI")) red = {WIFI_NOMBRE, WIFI_CLAVE};
#endif
}

void loop() {
  if (red.nombre.isEmpty()) configurarWifi();
  Pronostico p;
  time_t ahora = 0;
  const char *falla = traerClima(p, ahora);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  if (!falla) {
    struct tm d;
    localtime_r(&ahora, &d);
    Serial.printf("%02d/%02d %02d:%02d  %.1f C, nubes %d%%, %.0f hPa\n", d.tm_mday, d.tm_mon + 1,
                  d.tm_hour, d.tm_min, p.ahora.temp, p.ahora.nubes, p.ahora.presion);
    for (auto &c : p.f)
      Serial.printf("  +%2ldh  %5.1f C  nubes %3d%%  lluvia %.1f mm  viento %.1f m/s %3.0f\n",
                    (long)((c.t - ahora) / 3600), c.temp, c.nubes, c.lluvia, c.viento, c.vientoDir);
    paisaje.limpiar();
    paisaje.dibujar(p, ahora, FESTEJOS, N_FESTEJOS);
    pantalla.mostrar(fb);
    ultimoOk = millis();
    huboDibujo = true;
    avisado = false;
    Serial.println("Dibujo listo");
  } else {
    Serial.printf("FALLA: %s\n", falla);
    // Un corte corto no borra el paisaje; uno largo si, para no mostrar un clima viejo
    bool viejo = !huboDibujo || millis() - ultimoOk > HORAS_PARA_AVISAR * 3600000UL;
    if (viejo && !avisado) {
      dibujarFalla(paisaje, falla);
      pantalla.mostrar(fb);
      avisado = true;
    }
  }
  if (esperar((falla ? MINUTOS_SI_FALLA : MINUTOS_ENTRE_DIBUJOS) * 60000UL)) configurarWifi();
}
