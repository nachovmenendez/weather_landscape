// Lo que podes cambiar sin tocar el resto. El WiFi se configura desde el celular
#pragma once
#include "landscape.h"

// Montevideo
#define LATITUD  -34.9011
#define LONGITUD -56.1645
#define ZONA_HORARIA "<-03>3"     // UTC-3, sin horario de verano

#define MINUTOS_ENTRE_DIBUJOS 30
#define MINUTOS_SI_FALLA      5
#define HORAS_PARA_AVISAR     6   // sin datos por este tiempo: muestra un aviso

// dia, mes, hora, sprite, indice, x, y, horas que dura.
// Sprites para esto: "santa" 0, "stork" 0 y 1 (la ciguenia, para cumpleanios)
static const Festejo FESTEJOS[] = {
  {25, 12, 0, "santa", 0, -40, 36, 6},
};
static const int N_FESTEJOS = sizeof(FESTEJOS) / sizeof(FESTEJOS[0]);
