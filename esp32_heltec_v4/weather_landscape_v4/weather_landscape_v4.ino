// Weather Landscape autonomo: Heltec WiFi LoRa 32 V4 + e-Paper Waveshare 3.52".
// Basado en https://github.com/lds133/weather_landscape (MIT). Clima: open-meteo.com
//
// Arduino IDE: placa "ESP32S3 Dev Module", USB CDC On Boot: Enabled,
// Partition Scheme: Huge APP. No hace falta instalar librerias.
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "config.h"
#include "openmeteo.h"
#include "epd352.h"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Falta secrets.h: copia secrets.example.h con ese nombre y pone tu WiFi"
#endif

static uint8_t fb[360 * 240 / 8];
static Pantalla pantalla;
static double azar() { return (esp_random() >> 8) / 16777216.0; }
static Paisaje paisaje(fb, azar);

static uint32_t ultimoOk = 0;      // millis del ultimo dibujo bueno
static bool huboDibujo = false, avisado = false;

// Devuelve nullptr si salio bien, o el motivo de la falla
static const char *traerClima(Pronostico &p, time_t &ahora) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_NOMBRE, WIFI_CLAVE);
  for (uint32_t t0 = millis(); WiFi.status() != WL_CONNECTED; delay(100))
    if (millis() - t0 > 20000) return "No pude conectar al WiFi";
  Serial.printf("WiFi OK, %d dBm\n", WiFi.RSSI());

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

static void avisar(const char *motivo) {
  paisaje.limpiar();
  paisaje.sprite("house", 0, 164, 90);
  paisaje.texto("Sin datos del clima", 66, 110, 2);
  paisaje.texto(motivo, 180 - (int)strlen(motivo) * 3, 140);
  paisaje.texto("Sigo intentando cada 5 minutos", 90, 156);
  pantalla.mostrar(fb);
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pantalla.begin();
}

void loop() {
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
    if (viejo && !avisado) { avisar(falla); avisado = true; }
  }
  delay((falla ? MINUTOS_SI_FALLA : MINUTOS_ENTRE_DIBUJOS) * 60000UL);
}
