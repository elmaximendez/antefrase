#!/bin/bash
# Uso interno: pantalla virtual propia, sólo para ver el dibujo del plugin
P=/tmp/afp; rm -f $P; mkfifo $P
xvfb-run -a -s "-screen 0 1600x1000x24" bash -c '
/tmp/host '"$1"' < '"$P"' > /tmp/host.txt 2>&1 & H=$!
exec 3> '"$P"'
di(){ echo "$@" >&3; sleep ${ESP:-0.4}; }
cl(){ xdotool mousemove $1 $2; sleep .15; xdotool click 1; sleep ${3:-0.4}; }
foto(){ echo "foto /tmp/$1.ppm" >&3; sleep .6; ffmpeg -y -loglevel error -i /tmp/$1.ppm /tmp/$1.png; }
. '"$2"'
exec 3>&-; sleep 1; kill -0 $H 2>/dev/null && echo "sigue abierto" ; wait $H; echo "salida $?"'
cat /tmp/host.txt
