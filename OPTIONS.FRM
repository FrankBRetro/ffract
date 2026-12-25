; SpIDE form
form options "Options" dialog 296 312 modal
label l1 8 10 88 16 "Kind:"
combo kind 96 8 192 18 "Mandelbrot\nJulia\nBurning ship\nTricorn"
label l2 8 36 88 16 "Steps:"
edit most 96 36 56 16 "" max=5
label l3 160 36 128 16 "0: as needed"
label l4 8 60 88 16 "Middle x:"
edit x 96 60 192 16 "" max=22
label l5 8 80 88 16 "Middle y:"
edit y 96 80 192 16 "" max=22
label l6 8 100 88 16 "Width:"
edit width 96 100 192 16 "" max=22
label l7 8 124 88 16 "Julia x:"
edit jx 96 124 192 16 "" max=22
label l8 8 144 88 16 "Julia y:"
edit jy 96 144 192 16 "" max=22
label l9 8 172 88 16 "Works with:"
combo engine 96 170 192 18 "The best\n16 bits\n32 bits\n68882"
check quick 8 198 280 16 "Fill what is the same all round"
check own 8 218 280 16 "Its own 16 colours"
label l10 8 244 128 16 "Colours go"
spin spread 144 242 64 18 "1 20 1"
label l11 216 244 72 16 "at once"
label info 8 266 280 16 ""
button ok 32 288 96 16 "OK" default close
button cancel 168 288 96 16 "Cancel" cancel
