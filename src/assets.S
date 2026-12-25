.section .rodata
.macro asset n, f
.global \n
.global \n\()_end
.balign 16
\n:
.incbin "\f"
\n\()_end:
.byte 0
.endm
asset a_front, "front.jpg"
asset a_left, "left.jpg"
asset a_right, "right.jpg"
asset a_up, "up.jpg"
asset a_down, "down.jpg"
asset a_back, "back.jpg"
asset a_gun, "gun.png"
asset a_txt, "txt.ttf"
asset a_bold, "bold.ttf"
asset a_big, "big.ttf"
asset a_huge, "huge.ttf"
asset a_icon, "icon.png"
.section .note.GNU-stack,"",%progbits
