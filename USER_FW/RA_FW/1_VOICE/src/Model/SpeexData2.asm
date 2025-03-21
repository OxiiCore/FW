.section .rodata
.align 4

.global g_uSpeexData2Begin
.global g_uSpeexData2End

g_uSpeexData2Begin:
.incbin "../src/Model/DemoWaves8K_CHI.spxpack"
g_uSpeexData2End:
