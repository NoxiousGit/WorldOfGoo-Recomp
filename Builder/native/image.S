.section .wog,"ax",%progbits
.balign 16384
.hidden guest
.global guest
guest:
.incbin "work/arm64",0,0x11c000

.section .wdata,"aw",%progbits
.balign 16384
.hidden globals
.global globals
globals:
.incbin "work/arm64",0x11c000,0x10000
.space 0x30000
