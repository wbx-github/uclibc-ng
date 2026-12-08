/* Special .init and .fini section support for PowerPC64 (ELFv2).  */

	.section .init,"ax",@progbits
	addi	1,1,96
	ld	0,16(1)
	mtlr	0
	blr

	.section .fini,"ax",@progbits
	addi	1,1,96
	ld	0,16(1)
	mtlr	0
	blr
