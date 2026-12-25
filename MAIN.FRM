; SpIDE form
form main "FFract" window 304 216 sizable remember close=on_main_close key=on_main_key drop=on_drop resize=on_main_resize front=on_main_front
toolbar bar 0 0 304 24 "=HOME.IMG ~All of it\n=ZOOMIN.IMG ~Closer\n=ZOOMOUT.IMG ~Farther\n=UNDO.IMG ~Back\n-\n=COLOURS.IMG ~Colours:Rainbow;Fire;Ocean;Forest;Grey\n=OPTIONS.IMG ~Options\n=SAVE.IMG ~Save the picture\n=STOP.IMG ~Stop" click=on_bar across=stretch
canvas picture 0 24 304 192 "" draw=on_picture_draw click=on_picture_click across=stretch down=stretch
