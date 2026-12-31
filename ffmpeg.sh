#!/bin/bash
# Compila build/ffmpeg: un ffmpeg minimo (solo MP4 con H.264 o MPEG-4) que lee los videos de los juegos.
# Dentro del contenedor (ver README.md). Con CRUZADO= compila para el propio equipo.
set -e
cd "$(dirname "$0")"
V=9.1 SHA=1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433
CRUZADO=${CRUZADO-arm-linux-gnueabihf-}
D=$PWD/build/ffmpeg-$V
mkdir -p "$D"
[ -f "$D.tar.xz" ] || curl -fsSL -o "$D.tar.xz" "https://ffmpeg.org/releases/ffmpeg-$V.tar.xz"
echo "$SHA  $D.tar.xz" | sha256sum -c --quiet
[ -f "$D/configure" ] || tar -xf "$D.tar.xz" -C "$D" --strip-components=1
OPC=(--disable-everything --disable-autodetect --disable-doc --disable-debug --disable-network --disable-ffplay --disable-ffprobe
     --disable-avdevice --enable-protocol=file,pipe --enable-demuxer=mov --enable-decoder=h264,mpeg4
     --enable-parser=h264,mpeg4video --enable-filter=scale,format,null,trim --enable-encoder=wrapped_avframe
     --enable-muxer=yuv4mpegpipe)
[ -n "$CRUZADO" ] && OPC+=(--enable-cross-compile --cross-prefix="$CRUZADO" --arch=arm --target-os=linux
                           --extra-cflags="-w -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard")
mkdir -p build/ffmpeg-obj
cd build/ffmpeg-obj
"$D/configure" "${OPC[@]}" >/dev/null
make -j"$(nproc)" ffmpeg >/dev/null
"${CRUZADO}strip" -o ../ffmpeg ffmpeg
{ echo "ffmpeg $V, sin cambios: https://ffmpeg.org/releases/ffmpeg-$V.tar.xz"
  echo "configure ${OPC[*]}"; echo; cat "$D/COPYING.LGPLv2.1"; } >../LICENSE-ffmpeg
ls -l ../ffmpeg
