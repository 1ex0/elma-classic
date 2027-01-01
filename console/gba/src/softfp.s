@ Parts that have to be in assembly.
@
@ Additions of the physics come here instead of libgcc. The ARM version there
@ rounds wrongly in a rare case: the signs differ, one number is more than 2^32
@ times bigger, and the difference loses its top bit. Then it has dropped the
@ bit that decides. That case goes to exactsub in trig.cpp, all others to libgcc
@ (renamed to lib_* in the Makefile). A PC would show the same bits.

	.section .iwram.text, "ax", %progbits
	.arm
	.align 2
	.global __aeabi_dsub
	.global __aeabi_dadd
	.type __aeabi_dsub, %function
	.type __aeabi_dadd, %function
__aeabi_dsub:
	eor r3, r3, #0x80000000
__aeabi_dadd:
	teq r1, r3
	bpl lib_dadd
	mov ip, r1, lsl #1
	sub ip, ip, r3, lsl #1
	add ip, ip, #0x03e00000      @ 31 in the place of the exponent
	cmp ip, #0x07c00000
	blo lib_dadd
	b exactsub

@ The interrupt. The BIOS comes here in IRQ mode with a stack of 160 bytes, so
@ the work is done in system mode, on the big stack.
	.global interrupt
	.type interrupt, %function
interrupt:
	mrs r0, spsr
	push {r0, lr}
	msr cpsr_c, #0x9f            @ System mode, interrupts stay off
	push {r4, lr}
	bl vblank
	pop {r4, lr}
	msr cpsr_c, #0x92
	pop {r0, lr}
	msr spsr, r0
	bx lr
