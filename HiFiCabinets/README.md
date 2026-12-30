# HiFi Cabinets

Emulador de equipos hifi para el master, de Nostalgic Plugins. Plugin VST3 y programa independiente para Windows 10 y 11 (64 bits).

## Compilarlo en GitHub

1. Subí todo el contenido de esta carpeta al repositorio, incluida `.github`.
2. En **Actions**, esperá a que "Compilar HiFi Cabinets" quede en verde.
3. Entrá a esa compilación y descargá **INSTALADOR-HiFi-Cabinets**. Instala el plugin VST3 y el programa independiente.

La guía de uso completa está en `LEEME.txt`.

## Usarlo

- **Emulación / Original:** compara a volumen parejo. El plugin iguala el nivel promedio.
- **Volumen de escucha:** no sube el sonido. Define cuánto se exige al amplificador y al woofer.
- **Apagar al exportar:** al hacer render, la mezcla sale intacta. Funciona con los renders **offline**. Si renderizás en tiempo real (Online o 1x), apagalo a mano con **Original**.
- **Corregir monitores** y **Mi caja:** cargan una medición en texto (`.txt`, `.frd` o `.csv`) con frecuencia y dB por línea, como la que exporta REW.
- Doble clic en un valor para escribirlo. Doble clic en una perilla para volver al inicial.

## Licencias

Usa JUCE 8 (AGPLv3 o licencia JUCE). Con el repositorio público, el código cumple la AGPLv3. Las tipografías Geist y Michroma usan la SIL Open Font License, incluida en `Assets`.
