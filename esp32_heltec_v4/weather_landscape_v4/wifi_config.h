// WiFi configurable desde el celular. La red queda guardada en la memoria de la placa.
#pragma once
#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

struct Red { String nombre, clave; };

inline Red leerRed() {
  Preferences p;
  Red r;
  if (p.begin("paisaje", true)) {
    r.nombre = p.getString("red", "");
    r.clave = p.getString("clave", "");
    p.end();
  }
  return r;
}

inline void guardarRed(const Red &r) {
  Preferences p;
  p.begin("paisaje", false);
  p.putString("red", r.nombre);
  p.putString("clave", r.clave);
  p.end();
}

inline bool conectar(const Red &r) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(r.nombre.c_str(), r.clave.c_str());
  for (uint32_t t0 = millis(); WiFi.status() != WL_CONNECTED; delay(100))
    if (millis() - t0 > 20000) return false;
  Serial.printf("WiFi OK, %d dBm\n", WiFi.RSSI());
  return true;
}

inline String escaparHtml(String s) {
  s.replace("&", "&amp;"); s.replace("<", "&lt;"); s.replace(">", "&gt;");
  s.replace("\"", "&quot;"); s.replace("'", "&#39;");
  return s;
}

static const char PAGINA_INICIO[] = R"(<!doctype html><html lang="es"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Paisaje del clima</title>
<style>body{font:18px system-ui,sans-serif;max-width:24em;margin:2em auto;padding:0 1.2em;color:#111;background:#fff}
h1{font-size:1.4em}label{display:block;margin:1.2em 0 .3em}select,input[type=text],input[type=password],button{font:inherit;
width:100%;box-sizing:border-box;padding:.7em;border:2px solid #111;border-radius:0;background:#fff;color:#111}
button{margin-top:1.5em;background:#111;color:#fff}.v{font-size:.9em;margin-top:.6em}</style>
<h1>Conectar el paisaje al WiFi</h1>)";

// Crea una red propia y espera que alguien elija el WiFi desde el celular.
// mostrarQR(red, clave) dibuja la pantalla. maxMs = 0 espera para siempre.
template <class F>
bool portalWifi(Red &elegida, F mostrarQR, uint32_t maxMs) {
  static char nombreAP[16] = "", claveAP[9] = "";
  if (!*nombreAP) {                         // clave al azar: cambia en cada encendido
    snprintf(nombreAP, sizeof nombreAP, "Paisaje-%04X", (unsigned)(esp_random() & 0xFFFF));
    snprintf(claveAP, sizeof claveAP, "%08u", (unsigned)(esp_random() % 100000000));
  }
  WiFi.persistent(false);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_STA);
  String opciones;
  int n = WiFi.scanNetworks();              // ya vienen ordenadas por senial
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    bool repetida = s.isEmpty();
    for (int k = 0; k < i && !repetida; k++) repetida = WiFi.SSID(k) == s;
    if (!repetida) opciones += "<option>" + escaparHtml(s) + "</option>";
  }
  WiFi.scanDelete();

  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(nombreAP, claveAP)) return false;
  const IPAddress ip = WiFi.softAPIP();
  DNSServer dns;
  dns.start(53, "*", ip);                   // cualquier direccion lleva a la placa
  WebServer web(80);
  bool listo = false;

  web.on("/", HTTP_GET, [&] {
    web.send(200, "text/html; charset=utf-8", String(PAGINA_INICIO) +
      "<form method=post action=/guardar><label for=r>Tu red (2,4 GHz)</label><select id=r name=r>" + opciones +
      "<option value=''>Otra (escribirla abajo)</option></select>"
      "<label for=o>Otra red, si no aparece</label><input id=o name=o type=text autocapitalize=none autocorrect=off>"
      "<label for=c>Clave</label><input id=c name=c type=password autocapitalize=none autocorrect=off>"
      "<label class=v><input type=checkbox onclick=\"c.type=checked?'text':'password'\"> Mostrar la clave</label>"
      "<button>Conectar</button></form></html>");
  });
  web.on("/guardar", HTTP_POST, [&] {
    String otra = web.arg("o");
    elegida.nombre = otra.length() ? otra : web.arg("r");
    elegida.clave = web.arg("c");
    if (elegida.nombre.isEmpty()) { web.sendHeader("Location", "/"); web.send(303); return; }
    web.send(200, "text/html; charset=utf-8", String(PAGINA_INICIO) + "<p>Listo, me estoy conectando a <b>" +
      escaparHtml(elegida.nombre) + "</b>.</p><p>Mir&aacute; la pantalla: en menos de un minuto aparece el paisaje. "
      "Si la clave est&aacute; mal, vuelve a salir el QR.</p></html>");
    listo = true;
  });
  web.onNotFound([&] {                      // hace que el celular abra la pagina solo
    web.sendHeader("Location", "http://" + ip.toString() + "/");
    web.send(302, "text/plain", "");
  });
  web.begin();
  Serial.printf("Portal abierto: %s\n", nombreAP);
  mostrarQR(nombreAP, claveAP);

  for (uint32_t t0 = millis(); !listo && (!maxMs || millis() - t0 < maxMs);) {
    dns.processNextRequest();
    web.handleClient();
    delay(2);
  }
  for (uint32_t t0 = millis(); millis() - t0 < 1500;) { web.handleClient(); delay(2); }  // que llegue la respuesta
  web.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  return listo;
}
