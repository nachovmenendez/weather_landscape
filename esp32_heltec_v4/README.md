# Weather Landscape autónomo para Heltec V4 + e-Paper 3.52"

Port a C++ del dibujo original: la placa pide el pronóstico a [Open-Meteo](https://open-meteo.com) (sin clave), dibuja el paisaje en 360x240 y lo actualiza cada 30 minutos. No necesita servidor.

## Cableado (e-Paper Driver HAT → Heltec V4)

| HAT | V4 | HAT | V4 |
|---|---|---|---|
| VCC | 3V3 | DC | 39 |
| GND | GND | RST | 38 |
| DIN | 42 | BUSY | 4 |
| CLK | 41 | PWR | 6 |
| CS | 40 | | |

Interface Config en 0, Display Config en A.

## Cargarlo

1. Abrir `weather_landscape_v4.ino` en Arduino IDE. Placa **ESP32S3 Dev Module**, **USB CDC On Boot: Enabled**, **Partition Scheme: Huge APP**.
2. Subir. La pantalla muestra un QR: se escanea con el celular, se elige la red (2,4 GHz) y se pone la clave. Queda guardada en la placa.

Para cambiar de red, mantener apretado el botón PRG 3 segundos.

Ciudad, frecuencia y festejos se cambian en `config.h`; las medidas del paisaje, en `Medidas` (`landscape.h`).

## Diferencias con el original

- 24 h justas de ancho, relieve más marcado (5 px por grado) y números al doble de tamaño.
- Las nubes flotan a distintas alturas.
- La máxima y la mínima son siempre las que se ven en pantalla.
- Las flores de mediodía y medianoche ya no desaparecen cuando también entran el amanecer y el atardecer.

## Probar el dibujo en la compu

    g++ -std=c++17 -o /tmp/paisaje esp32_heltec_v4/test/test.cpp
    /tmp/paisaje $(date +%s) 1 < pronostico.json > paisaje.pbm

El generador de QR (`qrcodegen`) es de [Project Nayuki](https://www.nayuki.io/page/qr-code-generator-library), licencia MIT.
