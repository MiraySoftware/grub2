/*
 *  GRUB  --  GRand Unified Bootloader
 *  Copyright (C) 2020  Free Software Foundation, Inc.
 *
 *  GRUB is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  GRUB is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with GRUB.  If not, see <http://www.gnu.org/licenses/>;.
 */

/*
 * aarch64/ARM64 relocator code, heavily based on MIPS code
 * adapted by Chris Plant
 */

#include <grub/symbol.h>
	
	.p2align	4	/* force 16-byte alignment */

VARIABLE (grub_relocator_forward_start)

copycont1:	
	ldr x11,[x8]
	str	x11,[x9]
	add	x8,x8,#1
	add x9,x9,#1
	sub x10,x10,#1
	cbnz x10, copycont1

VARIABLE (grub_relocator_forward_end)

VARIABLE (grub_relocator_backward_start)

	add	x9,x9,x10
	add x8,x8,x10
	/* Backward movsl is implicitly off-by-one.  compensate that.  */
	sub x9,x9,#1
	sub x8,x8,#1
copycont2:	
	ldr x11,[x8]
	str x11,[x9]
	sub x8,x8,#1
	sub x9,x9,#1
	sub x10,x10, #1
	cbnz x10, copycont2


VARIABLE (grub_relocator_backward_end)

/* assumes that the multiboot entry, the kernel image, any module and the relocator code were flushed
   x0 -> function to jump to */
FUNCTION(grub_relocator_disable_mmu)
	/* we assume that the CurrentEL is >= 1 */
	mrs x8, CurrentEL

	/* retrieve SCTLR for the current EL */
	cmp x8, #0xC
	bne check_el2
	mrs x9, SCTLR_EL3
	b after_read
check_el2:
	cmp x8, #0x8
	bne check_el1
	mrs x9, SCTLR_EL2
	b after_read
check_el1:
	mrs x9, SCTLR_EL1

after_read:
	/* disable I, C and M */
	movn x10, #0x1005
	and x9, x9, x10

	/* update the SCTLR for the current EL and disable the existing exception vector */
	cmp x8, #0xC
	bne update_el2
	msr VBAR_EL3, xzr
	msr SCTLR_EL3, x9
	b after_update
update_el2:
	cmp x8, #0x8
	bne update_el1
	msr VBAR_EL2, xzr
	msr SCTLR_EL2, x9
	b after_update
update_el1:
	msr VBAR_EL1, xzr
	msr SCTLR_EL1, x9

after_update:
	dsb ish
	isb sy

	br x0

	ret
