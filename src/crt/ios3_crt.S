/*
 * Minimal C runtime start-up for iPhone OS 3.0 - 3.1.3 (armv7), replacing the crt1.o that
 * modern SDKs no longer ship. Executables targeting iOS < 6 use LC_UNIXTHREAD: dyld jumps
 * to `start` with argc at [sp]. This mirrors Apple's open-source Csu (start.s / dyld_glue):
 *   - start: computes argc/argv/envp/apple, calls main(), then exit();
 *   - dyld_stub_binding_helper + __DATA,__dyld: needed only by the classic (non-compressed)
 *     lazy binding that ld64 emits when the deployment target is < 3.1;
 *   - __DATA,__program_vars: tells dyld where NXArgc/NXArgv/environ/__progname live.
 */
	.syntax unified

	.text
	.align	2
	.code	32
	.globl	start
start:
	ldr	r0, [sp]		@ argc
	add	r1, sp, #4		@ argv
	add	r4, r0, #1
	add	r2, r1, r4, lsl #2	@ envp = &argv[argc + 1]
	bic	sp, sp, #7		@ 8-byte stack alignment (AAPCS)
	mov	r3, r2
Lapple:
	ldr	r4, [r3], #4		@ skip envp up to its NULL terminator
	cmp	r4, #0
	bne	Lapple			@ r3 = apple[]
	ldr	ip, L_argc		@ also store the program vars ourselves (dyld normally does)
	str	r0, [ip]
	ldr	ip, L_argv
	str	r1, [ip]
	ldr	ip, L_env
	str	r2, [ip]
	ldr	ip, L_prog
	ldr	r4, [r1]
	str	r4, [ip]
	bl	_main
	bl	_exit
	.long	0xe1200070		@ bkpt: never reached
	.align	2
L_argc:	.long	_NXArgc
L_argv:	.long	_NXArgv
L_env:	.long	_environ
L_prog:	.long	___progname

	.align	2
	.code	32
	.private_extern dyld_stub_binding_helper
dyld_stub_binding_helper:
	str	ip, [sp, #-4]!		@ push address of the lazy pointer (ip set by the stub)
	ldr	ip, L_mh
	str	ip, [sp, #-4]!		@ push mach header of this image
	ldr	ip, L_dyld
	ldr	pc, [ip]		@ jump to dyld's lazy binder (filled in by dyld)
	.align	2
L_mh:	.long	___dso_handle
L_dyld:	.long	ios3_dyld_section

	.section __DATA,__dyld,regular,no_dead_strip
	.align	2
ios3_dyld_section:
	.long	0			@ dyld_lazy_symbol_binding_entry_point (set by dyld)
	.long	0			@ dyld_func_lookup (set by dyld)
	.long	___dso_handle		@ ProgramVars
	.long	_NXArgc
	.long	_NXArgv
	.long	_environ
	.long	___progname

	.section __DATA,__program_vars,regular,no_dead_strip
	.align	2
	.long	___dso_handle
	.long	_NXArgc
	.long	_NXArgv
	.long	_environ
	.long	___progname
