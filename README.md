# HiFi Cabinets

Emulador de equipos hifi para el master, de Nostalgic Plugins. VST3 para Windows 10 y 11 (64 bits).

## Compilarlo en GitHub

1. Descomprimí el zip.
2. En GitHub creá un repositorio nuevo, por ejemplo `hifi-cabinets`.
3. En el repositorio: **Add file > Upload files**. Arrastrá todo lo que está **dentro** de la carpeta `HiFiCabinets`, incluida la carpeta `.github`.
4. Tocá **Commit changes**.
5. Abrí la pestaña **Actions** y esperá a que "Compilar VST3" quede en verde. Suele tardar entre 10 y 20 minutos.
6. Entrá a esa compilación y, abajo, en **Artifacts**, descargá **HiFi-Cabinets-Instalador**.

Si en Actions no aparece nada, faltó la carpeta `.github`: tocá **Add file > Create new file**, escribí `.github/workflows/compilar.yml` como nombre y pegá el contenido de ese archivo.

## Instalarlo en Reaper

1. Cerrá Reaper y ejecutá el instalador. Windows puede avisar que no reconoce el programa, porque no tiene firma digital: **Más información > Ejecutar de todas formas**.
2. En Reaper: **Options > Preferences > Plug-ins > VST > Re-scan**.
3. Ponelo último en la cadena del **Master**.

## Usarlo

- **Emulación / Original:** compara a volumen parejo. El plugin iguala el nivel promedio.
- **Volumen de escucha:** no sube el sonido. Define cuánto se exige al amplificador y al woofer.
- **Apagar al exportar:** al hacer render, la mezcla sale intacta. Funciona con los renders **offline**. Si renderizás en tiempo real (Online o 1x), apagalo a mano con **Original**.
- **Corregir monitores** y **Mi caja:** cargan una medición en texto (`.txt`, `.frd` o `.csv`) con frecuencia y dB por línea, como la que exporta REW.
- Doble clic en un valor para escribirlo. Doble clic en una perilla para volver al inicial.

## Licencias

Usa JUCE 8 (AGPLv3 o licencia JUCE). Con el repositorio público, el código cumple la AGPLv3. La tipografía Geist usa la SIL Open Font License, incluida en `Assets`.
