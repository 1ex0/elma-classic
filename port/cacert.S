// The root certificates for update.cpp. CACERT is the path of the file.
	.section .rodata
	.global Cacert, Cacertend
	.balign 4
Cacert:
	.incbin CACERT
	.byte 0
Cacertend:
	.byte 0
