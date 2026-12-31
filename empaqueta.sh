#!/bin/bash
# Deja en paquete/ la carpeta lista para copiar a la particion HOME de la consola, y en build/app/ la carpeta
# Interfaz: comprimida en un zip, es la app que instala el App Installer de goodluckOS.
cd "$(dirname "$0")" || exit 1
[ -f build/interfaz ] || { echo "falta build/interfaz (ver README.md)"; exit 1; }
P=paquete/.local/share/interfaz
mkdir -p "$P"
cp build/interfaz "$P/interfaz"
cp LICENSE "$P/LICENSE"
[ -f build/ffmpeg ] && cp build/ffmpeg build/LICENSE-ffmpeg "$P/"      # para los videos; ver ffmpeg.sh
chmod +x "$P/interfaz" "$P/volver.sh" paquete/.local/launcher.sh paquete/.local/launcher.puppy.sh
A=build/app/Interfaz
mkdir -p "$A"
cp app/activar.sh app/icon.png build/interfaz LICENSE paquete/LEEME.txt paquete/.local/launcher.sh "$A/"
[ -f build/ffmpeg ] && cp build/ffmpeg build/LICENSE-ffmpeg "$A/"
sed "s/@VERSION@/$(sed -n 's/^#define INTERFAZ_VERSION "\(.*\)"/\1/p' src/base.h)/" app/app.puppy >"$A/app.puppy"
find paquete build/app -type f | sort | while read -r f; do printf '%8d  %s\n' "$(stat -c %s "$f")" "$f"; done
