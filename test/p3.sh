sleep 2.5; cl 560 235 1.2; cl 60 396 .3
cl 766 464 .8; cl 60 396 .3; di listar        # Cinta
xdotool mousemove 64 696; xdotool mousedown 1; for i in 1 2 3 4; do xdotool mousemove_relative -- 0 10; sleep .05; done; xdotool mouseup 1; sleep .5
cl 800 594 .3; cl 270 638 .3; cl 1077 535 .5; di info; di listar; foto c1
di azar 700; sleep 3; di info; foto c2
cl 1040 34 .4; di play 12; sleep 9; di stop; di azar 100; cl 628 464 .8; foto c3; di guardar /tmp/e3.bin; di reabrir; sleep 1; di info; di salir; sleep 1.5
