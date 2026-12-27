sleep 2.5; cl 1040 34 .4; di play 12; sleep 8.5; di stop; di info
cl 628 464 1.2; foto a1            # Fantasma, suena solo
cl 60 396 .3                       # parar
cl 354 464 1; cl 60 396 .3         # Tartamudo
xdotool mousemove 64 696; xdotool mousedown 1; for i in 1 2 3 4 5 6; do xdotool mousemove_relative -- 0 10; sleep .05; done; xdotool mouseup 1; sleep .6
xdotool mousemove 980 280; sleep .1; xdotool click 1; sleep .7   # corte a mano
foto a2
xdotool mousemove 200 280; xdotool mousedown 1; for i in 1 2 3 4; do xdotool mousemove_relative -- 8 0; sleep .05; done; xdotool mouseup 1; sleep .6; di guardar /tmp/e1.bin; foto a3
cl 642 34 .6; cl 642 34 .6; cl 642 34 .6; foto a4               # deshacer tres veces
cl 742 34 .5; foto a5               # claro
di guardar /tmp/e2.bin; di reabrir; sleep 1.5; foto a6
di abrir /tmp/e1.bin; sleep 1; foto a7; di listar
di param 14 0.9; sleep .6; di bpm 140; sleep .8; foto a8
cl 930 396 .8; foto a9; ls -la ~/Antefrase
cl 800 34 1.2; foto b1; di info; di salir; sleep 1.5
