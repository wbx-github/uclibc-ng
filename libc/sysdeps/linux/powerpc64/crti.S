/* Special .init and .fini section support for PowerPC64 (ELFv2).  */

	.section .init,"ax",@progbits
	.p2align 2
	.globl	_init
	.type	_init, @function
_init:
	addis	2,12,.TOC.-_init@ha
	addi	2,2,.TOC.-_init@l
	.localentry _init,.-_init
	mflr	0
	std	0,16(1)
	stdu	1,-96(1)

	.section .fini,"ax",@progbits
	.p2align 2
	.globl	_fini
	.type	_fini, @function
_fini:
	addis	2,12,.TOC.-_fini@ha
	addi	2,2,.TOC.-_fini@l
	.localentry _fini,.-_fini
	mflr	0
	std	0,16(1)
	stdu	1,-96(1)
