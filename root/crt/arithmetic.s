
	.text
  .align 4
# Software shift helpers called by code the on-device compiler (root/bcc)
# generates for variable shift counts. Multiply, divide, and modulo are ISA
# instructions (docs/ISA.md), so their helpers are gone.
# shl and shr should check if second parameter is >16 and return 0 if so
# but im lazy and this works for now
	
# args passed in r1 and r2
# result returned in r1
	.global sleft_shift
sleft_shift:
	# check sign of r2
	# if negative, do right shift instead
	lui r3 0x80000000
	and r0 r3 r2
	bz  sls_loop
	sub r2 r0 r2
	jmp srs_loop
sls_loop: # repeated shift
	cmp r2 r0
	bz  sls_end
	add r2 r2 -1
	lsl r1 r1 1
	jmp sls_loop
sls_end:
	ret
	
	.global sright_shift
sright_shift:
	# check sign of r2
	# if negative, do left shift instead
	lui r3 0x80000000
	and r0 r3 r2
	bz  srs_loop
	sub r2 r0 r2
	jmp sls_loop
srs_loop: # repeated shift
	cmp r2 r0
	bz  srs_end
	add r2 r2 -1
	asr r1 r1 1
	jmp srs_loop
srs_end:
	ret

	.global uleft_shift
uleft_shift:
	# check sign of r2
	# if negative, do right shift instead
	lui r3 0x80000000
	and r0 r3 r2
	bz  uls_loop
	sub r2 r0 r2
	jmp urs_loop
uls_loop: # repeated shift
	cmp r2 r0
	bz  uls_end
	add r2 r2 -1
	lsl r1 r1 1
	jmp uls_loop
uls_end:
	ret
	
	.global uright_shift
uright_shift:
	# check sign of r2
	# if negative, do left shift instead
	lui r3 0x80000000
	and r0 r3 r2
	bz  urs_loop
	sub r2 r0 r2
	jmp uls_loop
urs_loop: # repeated shift
	cmp r2 r0
	bz  urs_end
	add r2 r2 -1
	lsr r1 r1 1
	jmp urs_loop
urs_end:
	ret
