# x87, scalar and packed float SSE, @PLT and @GOTPCREL: what gcc 4.7.4 writes
# for long double, float and double, and under -fpic. pxx assembles it byte
# for byte as GNU as does (the Makefile row compares .text and the reloc
# types). feature-gas-x87-for-gcc-4-7-4
	.text
	fchs
	fabs
	ftst
	fxam
	fld1
	fldl2t
	fldl2e
	fldpi
	fldlg2
	fldln2
	fldz
	f2xm1
	fyl2x
	fptan
	fpatan
	fxtract
	fprem1
	fdecstp
	fincstp
	fprem
	fyl2xp1
	fsqrt
	fsincos
	frndint
	fscale
	fsin
	fcos
	fnop
	fcompp
	fucompp
	fnclex
	fclex
	fninit
	finit
	faddp
	fmulp
	fsubp
	fsubrp
	fdivp
	fdivrp
	fxch
	fucom
	fucomp
	fcom
	fcomp
	flds (%rax)
	flds 8(%rsp)
	flds -24(%rbp)
	flds (%r12,%rcx,8)
	flds glob(%rip)
	fldl (%rax)
	fldl 8(%rsp)
	fldl -24(%rbp)
	fldl (%r12,%rcx,8)
	fldl glob(%rip)
	fldt (%rax)
	fldt 8(%rsp)
	fldt -24(%rbp)
	fldt (%r12,%rcx,8)
	fldt glob(%rip)
	fsts (%rax)
	fsts 8(%rsp)
	fsts -24(%rbp)
	fsts (%r12,%rcx,8)
	fsts glob(%rip)
	fstl (%rax)
	fstl 8(%rsp)
	fstl -24(%rbp)
	fstl (%r12,%rcx,8)
	fstl glob(%rip)
	fstps (%rax)
	fstps 8(%rsp)
	fstps -24(%rbp)
	fstps (%r12,%rcx,8)
	fstps glob(%rip)
	fstpl (%rax)
	fstpl 8(%rsp)
	fstpl -24(%rbp)
	fstpl (%r12,%rcx,8)
	fstpl glob(%rip)
	fstpt (%rax)
	fstpt 8(%rsp)
	fstpt -24(%rbp)
	fstpt (%r12,%rcx,8)
	fstpt glob(%rip)
	filds (%rax)
	filds 8(%rsp)
	filds -24(%rbp)
	filds (%r12,%rcx,8)
	filds glob(%rip)
	fildl (%rax)
	fildl 8(%rsp)
	fildl -24(%rbp)
	fildl (%r12,%rcx,8)
	fildl glob(%rip)
	fildll (%rax)
	fildll 8(%rsp)
	fildll -24(%rbp)
	fildll (%r12,%rcx,8)
	fildll glob(%rip)
	fildq (%rax)
	fildq 8(%rsp)
	fildq -24(%rbp)
	fildq (%r12,%rcx,8)
	fildq glob(%rip)
	fists (%rax)
	fists 8(%rsp)
	fists -24(%rbp)
	fists (%r12,%rcx,8)
	fists glob(%rip)
	fistl (%rax)
	fistl 8(%rsp)
	fistl -24(%rbp)
	fistl (%r12,%rcx,8)
	fistl glob(%rip)
	fistps (%rax)
	fistps 8(%rsp)
	fistps -24(%rbp)
	fistps (%r12,%rcx,8)
	fistps glob(%rip)
	fistpl (%rax)
	fistpl 8(%rsp)
	fistpl -24(%rbp)
	fistpl (%r12,%rcx,8)
	fistpl glob(%rip)
	fistpll (%rax)
	fistpll 8(%rsp)
	fistpll -24(%rbp)
	fistpll (%r12,%rcx,8)
	fistpll glob(%rip)
	fistpq (%rax)
	fistpq 8(%rsp)
	fistpq -24(%rbp)
	fistpq (%r12,%rcx,8)
	fistpq glob(%rip)
	fisttps (%rax)
	fisttps 8(%rsp)
	fisttps -24(%rbp)
	fisttps (%r12,%rcx,8)
	fisttps glob(%rip)
	fisttpl (%rax)
	fisttpl 8(%rsp)
	fisttpl -24(%rbp)
	fisttpl (%r12,%rcx,8)
	fisttpl glob(%rip)
	fisttpll (%rax)
	fisttpll 8(%rsp)
	fisttpll -24(%rbp)
	fisttpll (%r12,%rcx,8)
	fisttpll glob(%rip)
	fisttpq (%rax)
	fisttpq 8(%rsp)
	fisttpq -24(%rbp)
	fisttpq (%r12,%rcx,8)
	fisttpq glob(%rip)
	fadds (%rax)
	fadds 8(%rsp)
	fadds -24(%rbp)
	fadds (%r12,%rcx,8)
	fadds glob(%rip)
	faddl (%rax)
	faddl 8(%rsp)
	faddl -24(%rbp)
	faddl (%r12,%rcx,8)
	faddl glob(%rip)
	fiadds (%rax)
	fiadds 8(%rsp)
	fiadds -24(%rbp)
	fiadds (%r12,%rcx,8)
	fiadds glob(%rip)
	fiaddl (%rax)
	fiaddl 8(%rsp)
	fiaddl -24(%rbp)
	fiaddl (%r12,%rcx,8)
	fiaddl glob(%rip)
	fmuls (%rax)
	fmuls 8(%rsp)
	fmuls -24(%rbp)
	fmuls (%r12,%rcx,8)
	fmuls glob(%rip)
	fmull (%rax)
	fmull 8(%rsp)
	fmull -24(%rbp)
	fmull (%r12,%rcx,8)
	fmull glob(%rip)
	fimuls (%rax)
	fimuls 8(%rsp)
	fimuls -24(%rbp)
	fimuls (%r12,%rcx,8)
	fimuls glob(%rip)
	fimull (%rax)
	fimull 8(%rsp)
	fimull -24(%rbp)
	fimull (%r12,%rcx,8)
	fimull glob(%rip)
	fcoms (%rax)
	fcoms 8(%rsp)
	fcoms -24(%rbp)
	fcoms (%r12,%rcx,8)
	fcoms glob(%rip)
	fcoml (%rax)
	fcoml 8(%rsp)
	fcoml -24(%rbp)
	fcoml (%r12,%rcx,8)
	fcoml glob(%rip)
	ficoms (%rax)
	ficoms 8(%rsp)
	ficoms -24(%rbp)
	ficoms (%r12,%rcx,8)
	ficoms glob(%rip)
	ficoml (%rax)
	ficoml 8(%rsp)
	ficoml -24(%rbp)
	ficoml (%r12,%rcx,8)
	ficoml glob(%rip)
	fcomps (%rax)
	fcomps 8(%rsp)
	fcomps -24(%rbp)
	fcomps (%r12,%rcx,8)
	fcomps glob(%rip)
	fcompl (%rax)
	fcompl 8(%rsp)
	fcompl -24(%rbp)
	fcompl (%r12,%rcx,8)
	fcompl glob(%rip)
	ficomps (%rax)
	ficomps 8(%rsp)
	ficomps -24(%rbp)
	ficomps (%r12,%rcx,8)
	ficomps glob(%rip)
	ficompl (%rax)
	ficompl 8(%rsp)
	ficompl -24(%rbp)
	ficompl (%r12,%rcx,8)
	ficompl glob(%rip)
	fsubs (%rax)
	fsubs 8(%rsp)
	fsubs -24(%rbp)
	fsubs (%r12,%rcx,8)
	fsubs glob(%rip)
	fsubl (%rax)
	fsubl 8(%rsp)
	fsubl -24(%rbp)
	fsubl (%r12,%rcx,8)
	fsubl glob(%rip)
	fisubs (%rax)
	fisubs 8(%rsp)
	fisubs -24(%rbp)
	fisubs (%r12,%rcx,8)
	fisubs glob(%rip)
	fisubl (%rax)
	fisubl 8(%rsp)
	fisubl -24(%rbp)
	fisubl (%r12,%rcx,8)
	fisubl glob(%rip)
	fsubrs (%rax)
	fsubrs 8(%rsp)
	fsubrs -24(%rbp)
	fsubrs (%r12,%rcx,8)
	fsubrs glob(%rip)
	fsubrl (%rax)
	fsubrl 8(%rsp)
	fsubrl -24(%rbp)
	fsubrl (%r12,%rcx,8)
	fsubrl glob(%rip)
	fisubrs (%rax)
	fisubrs 8(%rsp)
	fisubrs -24(%rbp)
	fisubrs (%r12,%rcx,8)
	fisubrs glob(%rip)
	fisubrl (%rax)
	fisubrl 8(%rsp)
	fisubrl -24(%rbp)
	fisubrl (%r12,%rcx,8)
	fisubrl glob(%rip)
	fdivs (%rax)
	fdivs 8(%rsp)
	fdivs -24(%rbp)
	fdivs (%r12,%rcx,8)
	fdivs glob(%rip)
	fdivl (%rax)
	fdivl 8(%rsp)
	fdivl -24(%rbp)
	fdivl (%r12,%rcx,8)
	fdivl glob(%rip)
	fidivs (%rax)
	fidivs 8(%rsp)
	fidivs -24(%rbp)
	fidivs (%r12,%rcx,8)
	fidivs glob(%rip)
	fidivl (%rax)
	fidivl 8(%rsp)
	fidivl -24(%rbp)
	fidivl (%r12,%rcx,8)
	fidivl glob(%rip)
	fdivrs (%rax)
	fdivrs 8(%rsp)
	fdivrs -24(%rbp)
	fdivrs (%r12,%rcx,8)
	fdivrs glob(%rip)
	fdivrl (%rax)
	fdivrl 8(%rsp)
	fdivrl -24(%rbp)
	fdivrl (%r12,%rcx,8)
	fdivrl glob(%rip)
	fidivrs (%rax)
	fidivrs 8(%rsp)
	fidivrs -24(%rbp)
	fidivrs (%r12,%rcx,8)
	fidivrs glob(%rip)
	fidivrl (%rax)
	fidivrl 8(%rsp)
	fidivrl -24(%rbp)
	fidivrl (%r12,%rcx,8)
	fidivrl glob(%rip)
	fadd %st(0), %st
	fadd %st, %st(0)
	faddp %st, %st(0)
	fadd %st(0)
	faddp %st(0)
	fmul %st(0), %st
	fmul %st, %st(0)
	fmulp %st, %st(0)
	fmul %st(0)
	fmulp %st(0)
	fsub %st(0), %st
	fsub %st, %st(0)
	fsubp %st, %st(0)
	fsub %st(0)
	fsubp %st(0)
	fsubr %st(0), %st
	fsubr %st, %st(0)
	fsubrp %st, %st(0)
	fsubr %st(0)
	fsubrp %st(0)
	fdiv %st(0), %st
	fdiv %st, %st(0)
	fdivp %st, %st(0)
	fdiv %st(0)
	fdivp %st(0)
	fdivr %st(0), %st
	fdivr %st, %st(0)
	fdivrp %st, %st(0)
	fdivr %st(0)
	fdivrp %st(0)
	fld %st(0)
	fst %st(0)
	fstp %st(0)
	fxch %st(0)
	fucom %st(0)
	fucomp %st(0)
	fcom %st(0)
	fcomp %st(0)
	ffree %st(0)
	fcomi %st(0), %st
	fcomip %st(0), %st
	fucomi %st(0), %st
	fucomip %st(0), %st
	fcmovb %st(0), %st
	fcmove %st(0), %st
	fcmovbe %st(0), %st
	fcmovu %st(0), %st
	fcmovnb %st(0), %st
	fcmovne %st(0), %st
	fcmovnbe %st(0), %st
	fcmovnu %st(0), %st
	fcmovae %st(0), %st
	fcmova %st(0), %st
	fcmovnae %st(0), %st
	fcmovna %st(0), %st
	fadd %st(1), %st
	fadd %st, %st(1)
	faddp %st, %st(1)
	fadd %st(1)
	faddp %st(1)
	fmul %st(1), %st
	fmul %st, %st(1)
	fmulp %st, %st(1)
	fmul %st(1)
	fmulp %st(1)
	fsub %st(1), %st
	fsub %st, %st(1)
	fsubp %st, %st(1)
	fsub %st(1)
	fsubp %st(1)
	fsubr %st(1), %st
	fsubr %st, %st(1)
	fsubrp %st, %st(1)
	fsubr %st(1)
	fsubrp %st(1)
	fdiv %st(1), %st
	fdiv %st, %st(1)
	fdivp %st, %st(1)
	fdiv %st(1)
	fdivp %st(1)
	fdivr %st(1), %st
	fdivr %st, %st(1)
	fdivrp %st, %st(1)
	fdivr %st(1)
	fdivrp %st(1)
	fld %st(1)
	fst %st(1)
	fstp %st(1)
	fxch %st(1)
	fucom %st(1)
	fucomp %st(1)
	fcom %st(1)
	fcomp %st(1)
	ffree %st(1)
	fcomi %st(1), %st
	fcomip %st(1), %st
	fucomi %st(1), %st
	fucomip %st(1), %st
	fcmovb %st(1), %st
	fcmove %st(1), %st
	fcmovbe %st(1), %st
	fcmovu %st(1), %st
	fcmovnb %st(1), %st
	fcmovne %st(1), %st
	fcmovnbe %st(1), %st
	fcmovnu %st(1), %st
	fcmovae %st(1), %st
	fcmova %st(1), %st
	fcmovnae %st(1), %st
	fcmovna %st(1), %st
	fadd %st(2), %st
	fadd %st, %st(2)
	faddp %st, %st(2)
	fadd %st(2)
	faddp %st(2)
	fmul %st(2), %st
	fmul %st, %st(2)
	fmulp %st, %st(2)
	fmul %st(2)
	fmulp %st(2)
	fsub %st(2), %st
	fsub %st, %st(2)
	fsubp %st, %st(2)
	fsub %st(2)
	fsubp %st(2)
	fsubr %st(2), %st
	fsubr %st, %st(2)
	fsubrp %st, %st(2)
	fsubr %st(2)
	fsubrp %st(2)
	fdiv %st(2), %st
	fdiv %st, %st(2)
	fdivp %st, %st(2)
	fdiv %st(2)
	fdivp %st(2)
	fdivr %st(2), %st
	fdivr %st, %st(2)
	fdivrp %st, %st(2)
	fdivr %st(2)
	fdivrp %st(2)
	fld %st(2)
	fst %st(2)
	fstp %st(2)
	fxch %st(2)
	fucom %st(2)
	fucomp %st(2)
	fcom %st(2)
	fcomp %st(2)
	ffree %st(2)
	fcomi %st(2), %st
	fcomip %st(2), %st
	fucomi %st(2), %st
	fucomip %st(2), %st
	fcmovb %st(2), %st
	fcmove %st(2), %st
	fcmovbe %st(2), %st
	fcmovu %st(2), %st
	fcmovnb %st(2), %st
	fcmovne %st(2), %st
	fcmovnbe %st(2), %st
	fcmovnu %st(2), %st
	fcmovae %st(2), %st
	fcmova %st(2), %st
	fcmovnae %st(2), %st
	fcmovna %st(2), %st
	fadd %st(3), %st
	fadd %st, %st(3)
	faddp %st, %st(3)
	fadd %st(3)
	faddp %st(3)
	fmul %st(3), %st
	fmul %st, %st(3)
	fmulp %st, %st(3)
	fmul %st(3)
	fmulp %st(3)
	fsub %st(3), %st
	fsub %st, %st(3)
	fsubp %st, %st(3)
	fsub %st(3)
	fsubp %st(3)
	fsubr %st(3), %st
	fsubr %st, %st(3)
	fsubrp %st, %st(3)
	fsubr %st(3)
	fsubrp %st(3)
	fdiv %st(3), %st
	fdiv %st, %st(3)
	fdivp %st, %st(3)
	fdiv %st(3)
	fdivp %st(3)
	fdivr %st(3), %st
	fdivr %st, %st(3)
	fdivrp %st, %st(3)
	fdivr %st(3)
	fdivrp %st(3)
	fld %st(3)
	fst %st(3)
	fstp %st(3)
	fxch %st(3)
	fucom %st(3)
	fucomp %st(3)
	fcom %st(3)
	fcomp %st(3)
	ffree %st(3)
	fcomi %st(3), %st
	fcomip %st(3), %st
	fucomi %st(3), %st
	fucomip %st(3), %st
	fcmovb %st(3), %st
	fcmove %st(3), %st
	fcmovbe %st(3), %st
	fcmovu %st(3), %st
	fcmovnb %st(3), %st
	fcmovne %st(3), %st
	fcmovnbe %st(3), %st
	fcmovnu %st(3), %st
	fcmovae %st(3), %st
	fcmova %st(3), %st
	fcmovnae %st(3), %st
	fcmovna %st(3), %st
	fadd %st(4), %st
	fadd %st, %st(4)
	faddp %st, %st(4)
	fadd %st(4)
	faddp %st(4)
	fmul %st(4), %st
	fmul %st, %st(4)
	fmulp %st, %st(4)
	fmul %st(4)
	fmulp %st(4)
	fsub %st(4), %st
	fsub %st, %st(4)
	fsubp %st, %st(4)
	fsub %st(4)
	fsubp %st(4)
	fsubr %st(4), %st
	fsubr %st, %st(4)
	fsubrp %st, %st(4)
	fsubr %st(4)
	fsubrp %st(4)
	fdiv %st(4), %st
	fdiv %st, %st(4)
	fdivp %st, %st(4)
	fdiv %st(4)
	fdivp %st(4)
	fdivr %st(4), %st
	fdivr %st, %st(4)
	fdivrp %st, %st(4)
	fdivr %st(4)
	fdivrp %st(4)
	fld %st(4)
	fst %st(4)
	fstp %st(4)
	fxch %st(4)
	fucom %st(4)
	fucomp %st(4)
	fcom %st(4)
	fcomp %st(4)
	ffree %st(4)
	fcomi %st(4), %st
	fcomip %st(4), %st
	fucomi %st(4), %st
	fucomip %st(4), %st
	fcmovb %st(4), %st
	fcmove %st(4), %st
	fcmovbe %st(4), %st
	fcmovu %st(4), %st
	fcmovnb %st(4), %st
	fcmovne %st(4), %st
	fcmovnbe %st(4), %st
	fcmovnu %st(4), %st
	fcmovae %st(4), %st
	fcmova %st(4), %st
	fcmovnae %st(4), %st
	fcmovna %st(4), %st
	fadd %st(5), %st
	fadd %st, %st(5)
	faddp %st, %st(5)
	fadd %st(5)
	faddp %st(5)
	fmul %st(5), %st
	fmul %st, %st(5)
	fmulp %st, %st(5)
	fmul %st(5)
	fmulp %st(5)
	fsub %st(5), %st
	fsub %st, %st(5)
	fsubp %st, %st(5)
	fsub %st(5)
	fsubp %st(5)
	fsubr %st(5), %st
	fsubr %st, %st(5)
	fsubrp %st, %st(5)
	fsubr %st(5)
	fsubrp %st(5)
	fdiv %st(5), %st
	fdiv %st, %st(5)
	fdivp %st, %st(5)
	fdiv %st(5)
	fdivp %st(5)
	fdivr %st(5), %st
	fdivr %st, %st(5)
	fdivrp %st, %st(5)
	fdivr %st(5)
	fdivrp %st(5)
	fld %st(5)
	fst %st(5)
	fstp %st(5)
	fxch %st(5)
	fucom %st(5)
	fucomp %st(5)
	fcom %st(5)
	fcomp %st(5)
	ffree %st(5)
	fcomi %st(5), %st
	fcomip %st(5), %st
	fucomi %st(5), %st
	fucomip %st(5), %st
	fcmovb %st(5), %st
	fcmove %st(5), %st
	fcmovbe %st(5), %st
	fcmovu %st(5), %st
	fcmovnb %st(5), %st
	fcmovne %st(5), %st
	fcmovnbe %st(5), %st
	fcmovnu %st(5), %st
	fcmovae %st(5), %st
	fcmova %st(5), %st
	fcmovnae %st(5), %st
	fcmovna %st(5), %st
	fadd %st(6), %st
	fadd %st, %st(6)
	faddp %st, %st(6)
	fadd %st(6)
	faddp %st(6)
	fmul %st(6), %st
	fmul %st, %st(6)
	fmulp %st, %st(6)
	fmul %st(6)
	fmulp %st(6)
	fsub %st(6), %st
	fsub %st, %st(6)
	fsubp %st, %st(6)
	fsub %st(6)
	fsubp %st(6)
	fsubr %st(6), %st
	fsubr %st, %st(6)
	fsubrp %st, %st(6)
	fsubr %st(6)
	fsubrp %st(6)
	fdiv %st(6), %st
	fdiv %st, %st(6)
	fdivp %st, %st(6)
	fdiv %st(6)
	fdivp %st(6)
	fdivr %st(6), %st
	fdivr %st, %st(6)
	fdivrp %st, %st(6)
	fdivr %st(6)
	fdivrp %st(6)
	fld %st(6)
	fst %st(6)
	fstp %st(6)
	fxch %st(6)
	fucom %st(6)
	fucomp %st(6)
	fcom %st(6)
	fcomp %st(6)
	ffree %st(6)
	fcomi %st(6), %st
	fcomip %st(6), %st
	fucomi %st(6), %st
	fucomip %st(6), %st
	fcmovb %st(6), %st
	fcmove %st(6), %st
	fcmovbe %st(6), %st
	fcmovu %st(6), %st
	fcmovnb %st(6), %st
	fcmovne %st(6), %st
	fcmovnbe %st(6), %st
	fcmovnu %st(6), %st
	fcmovae %st(6), %st
	fcmova %st(6), %st
	fcmovnae %st(6), %st
	fcmovna %st(6), %st
	fadd %st(7), %st
	fadd %st, %st(7)
	faddp %st, %st(7)
	fadd %st(7)
	faddp %st(7)
	fmul %st(7), %st
	fmul %st, %st(7)
	fmulp %st, %st(7)
	fmul %st(7)
	fmulp %st(7)
	fsub %st(7), %st
	fsub %st, %st(7)
	fsubp %st, %st(7)
	fsub %st(7)
	fsubp %st(7)
	fsubr %st(7), %st
	fsubr %st, %st(7)
	fsubrp %st, %st(7)
	fsubr %st(7)
	fsubrp %st(7)
	fdiv %st(7), %st
	fdiv %st, %st(7)
	fdivp %st, %st(7)
	fdiv %st(7)
	fdivp %st(7)
	fdivr %st(7), %st
	fdivr %st, %st(7)
	fdivrp %st, %st(7)
	fdivr %st(7)
	fdivrp %st(7)
	fld %st(7)
	fst %st(7)
	fstp %st(7)
	fxch %st(7)
	fucom %st(7)
	fucomp %st(7)
	fcom %st(7)
	fcomp %st(7)
	ffree %st(7)
	fcomi %st(7), %st
	fcomip %st(7), %st
	fucomi %st(7), %st
	fucomip %st(7), %st
	fcmovb %st(7), %st
	fcmove %st(7), %st
	fcmovbe %st(7), %st
	fcmovu %st(7), %st
	fcmovnb %st(7), %st
	fcmovne %st(7), %st
	fcmovnbe %st(7), %st
	fcmovnu %st(7), %st
	fcmovae %st(7), %st
	fcmova %st(7), %st
	fcmovnae %st(7), %st
	fcmovna %st(7), %st
	fstp %st
	fld %st
	addsd %xmm1, %xmm0
	addsd %xmm1, %xmm12
	addsd %xmm9, %xmm0
	addsd %xmm9, %xmm12
	addsd (%rax), %xmm0
	addsd (%rax), %xmm12
	addsd 8(%rsp), %xmm0
	addsd 8(%rsp), %xmm12
	addsd .LC0(%rip), %xmm0
	addsd .LC0(%rip), %xmm12
	addsd -8(%rbp,%rcx,4), %xmm0
	addsd -8(%rbp,%rcx,4), %xmm12
	addss %xmm1, %xmm0
	addss %xmm1, %xmm12
	addss %xmm9, %xmm0
	addss %xmm9, %xmm12
	addss (%rax), %xmm0
	addss (%rax), %xmm12
	addss 8(%rsp), %xmm0
	addss 8(%rsp), %xmm12
	addss .LC0(%rip), %xmm0
	addss .LC0(%rip), %xmm12
	addss -8(%rbp,%rcx,4), %xmm0
	addss -8(%rbp,%rcx,4), %xmm12
	subsd %xmm1, %xmm0
	subsd %xmm1, %xmm12
	subsd %xmm9, %xmm0
	subsd %xmm9, %xmm12
	subsd (%rax), %xmm0
	subsd (%rax), %xmm12
	subsd 8(%rsp), %xmm0
	subsd 8(%rsp), %xmm12
	subsd .LC0(%rip), %xmm0
	subsd .LC0(%rip), %xmm12
	subsd -8(%rbp,%rcx,4), %xmm0
	subsd -8(%rbp,%rcx,4), %xmm12
	subss %xmm1, %xmm0
	subss %xmm1, %xmm12
	subss %xmm9, %xmm0
	subss %xmm9, %xmm12
	subss (%rax), %xmm0
	subss (%rax), %xmm12
	subss 8(%rsp), %xmm0
	subss 8(%rsp), %xmm12
	subss .LC0(%rip), %xmm0
	subss .LC0(%rip), %xmm12
	subss -8(%rbp,%rcx,4), %xmm0
	subss -8(%rbp,%rcx,4), %xmm12
	mulsd %xmm1, %xmm0
	mulsd %xmm1, %xmm12
	mulsd %xmm9, %xmm0
	mulsd %xmm9, %xmm12
	mulsd (%rax), %xmm0
	mulsd (%rax), %xmm12
	mulsd 8(%rsp), %xmm0
	mulsd 8(%rsp), %xmm12
	mulsd .LC0(%rip), %xmm0
	mulsd .LC0(%rip), %xmm12
	mulsd -8(%rbp,%rcx,4), %xmm0
	mulsd -8(%rbp,%rcx,4), %xmm12
	mulss %xmm1, %xmm0
	mulss %xmm1, %xmm12
	mulss %xmm9, %xmm0
	mulss %xmm9, %xmm12
	mulss (%rax), %xmm0
	mulss (%rax), %xmm12
	mulss 8(%rsp), %xmm0
	mulss 8(%rsp), %xmm12
	mulss .LC0(%rip), %xmm0
	mulss .LC0(%rip), %xmm12
	mulss -8(%rbp,%rcx,4), %xmm0
	mulss -8(%rbp,%rcx,4), %xmm12
	divsd %xmm1, %xmm0
	divsd %xmm1, %xmm12
	divsd %xmm9, %xmm0
	divsd %xmm9, %xmm12
	divsd (%rax), %xmm0
	divsd (%rax), %xmm12
	divsd 8(%rsp), %xmm0
	divsd 8(%rsp), %xmm12
	divsd .LC0(%rip), %xmm0
	divsd .LC0(%rip), %xmm12
	divsd -8(%rbp,%rcx,4), %xmm0
	divsd -8(%rbp,%rcx,4), %xmm12
	divss %xmm1, %xmm0
	divss %xmm1, %xmm12
	divss %xmm9, %xmm0
	divss %xmm9, %xmm12
	divss (%rax), %xmm0
	divss (%rax), %xmm12
	divss 8(%rsp), %xmm0
	divss 8(%rsp), %xmm12
	divss .LC0(%rip), %xmm0
	divss .LC0(%rip), %xmm12
	divss -8(%rbp,%rcx,4), %xmm0
	divss -8(%rbp,%rcx,4), %xmm12
	sqrtsd %xmm1, %xmm0
	sqrtsd %xmm1, %xmm12
	sqrtsd %xmm9, %xmm0
	sqrtsd %xmm9, %xmm12
	sqrtsd (%rax), %xmm0
	sqrtsd (%rax), %xmm12
	sqrtsd 8(%rsp), %xmm0
	sqrtsd 8(%rsp), %xmm12
	sqrtsd .LC0(%rip), %xmm0
	sqrtsd .LC0(%rip), %xmm12
	sqrtsd -8(%rbp,%rcx,4), %xmm0
	sqrtsd -8(%rbp,%rcx,4), %xmm12
	sqrtss %xmm1, %xmm0
	sqrtss %xmm1, %xmm12
	sqrtss %xmm9, %xmm0
	sqrtss %xmm9, %xmm12
	sqrtss (%rax), %xmm0
	sqrtss (%rax), %xmm12
	sqrtss 8(%rsp), %xmm0
	sqrtss 8(%rsp), %xmm12
	sqrtss .LC0(%rip), %xmm0
	sqrtss .LC0(%rip), %xmm12
	sqrtss -8(%rbp,%rcx,4), %xmm0
	sqrtss -8(%rbp,%rcx,4), %xmm12
	comisd %xmm1, %xmm0
	comisd %xmm1, %xmm12
	comisd %xmm9, %xmm0
	comisd %xmm9, %xmm12
	comisd (%rax), %xmm0
	comisd (%rax), %xmm12
	comisd 8(%rsp), %xmm0
	comisd 8(%rsp), %xmm12
	comisd .LC0(%rip), %xmm0
	comisd .LC0(%rip), %xmm12
	comisd -8(%rbp,%rcx,4), %xmm0
	comisd -8(%rbp,%rcx,4), %xmm12
	comiss %xmm1, %xmm0
	comiss %xmm1, %xmm12
	comiss %xmm9, %xmm0
	comiss %xmm9, %xmm12
	comiss (%rax), %xmm0
	comiss (%rax), %xmm12
	comiss 8(%rsp), %xmm0
	comiss 8(%rsp), %xmm12
	comiss .LC0(%rip), %xmm0
	comiss .LC0(%rip), %xmm12
	comiss -8(%rbp,%rcx,4), %xmm0
	comiss -8(%rbp,%rcx,4), %xmm12
	ucomisd %xmm1, %xmm0
	ucomisd %xmm1, %xmm12
	ucomisd %xmm9, %xmm0
	ucomisd %xmm9, %xmm12
	ucomisd (%rax), %xmm0
	ucomisd (%rax), %xmm12
	ucomisd 8(%rsp), %xmm0
	ucomisd 8(%rsp), %xmm12
	ucomisd .LC0(%rip), %xmm0
	ucomisd .LC0(%rip), %xmm12
	ucomisd -8(%rbp,%rcx,4), %xmm0
	ucomisd -8(%rbp,%rcx,4), %xmm12
	ucomiss %xmm1, %xmm0
	ucomiss %xmm1, %xmm12
	ucomiss %xmm9, %xmm0
	ucomiss %xmm9, %xmm12
	ucomiss (%rax), %xmm0
	ucomiss (%rax), %xmm12
	ucomiss 8(%rsp), %xmm0
	ucomiss 8(%rsp), %xmm12
	ucomiss .LC0(%rip), %xmm0
	ucomiss .LC0(%rip), %xmm12
	ucomiss -8(%rbp,%rcx,4), %xmm0
	ucomiss -8(%rbp,%rcx,4), %xmm12
	cvtsd2ss %xmm1, %xmm0
	cvtsd2ss %xmm1, %xmm12
	cvtsd2ss %xmm9, %xmm0
	cvtsd2ss %xmm9, %xmm12
	cvtsd2ss (%rax), %xmm0
	cvtsd2ss (%rax), %xmm12
	cvtsd2ss 8(%rsp), %xmm0
	cvtsd2ss 8(%rsp), %xmm12
	cvtsd2ss .LC0(%rip), %xmm0
	cvtsd2ss .LC0(%rip), %xmm12
	cvtsd2ss -8(%rbp,%rcx,4), %xmm0
	cvtsd2ss -8(%rbp,%rcx,4), %xmm12
	cvtss2sd %xmm1, %xmm0
	cvtss2sd %xmm1, %xmm12
	cvtss2sd %xmm9, %xmm0
	cvtss2sd %xmm9, %xmm12
	cvtss2sd (%rax), %xmm0
	cvtss2sd (%rax), %xmm12
	cvtss2sd 8(%rsp), %xmm0
	cvtss2sd 8(%rsp), %xmm12
	cvtss2sd .LC0(%rip), %xmm0
	cvtss2sd .LC0(%rip), %xmm12
	cvtss2sd -8(%rbp,%rcx,4), %xmm0
	cvtss2sd -8(%rbp,%rcx,4), %xmm12
	xorpd %xmm1, %xmm0
	xorpd %xmm1, %xmm12
	xorpd %xmm9, %xmm0
	xorpd %xmm9, %xmm12
	xorpd (%rax), %xmm0
	xorpd (%rax), %xmm12
	xorpd 8(%rsp), %xmm0
	xorpd 8(%rsp), %xmm12
	xorpd .LC0(%rip), %xmm0
	xorpd .LC0(%rip), %xmm12
	xorpd -8(%rbp,%rcx,4), %xmm0
	xorpd -8(%rbp,%rcx,4), %xmm12
	xorps %xmm1, %xmm0
	xorps %xmm1, %xmm12
	xorps %xmm9, %xmm0
	xorps %xmm9, %xmm12
	xorps (%rax), %xmm0
	xorps (%rax), %xmm12
	xorps 8(%rsp), %xmm0
	xorps 8(%rsp), %xmm12
	xorps .LC0(%rip), %xmm0
	xorps .LC0(%rip), %xmm12
	xorps -8(%rbp,%rcx,4), %xmm0
	xorps -8(%rbp,%rcx,4), %xmm12
	andpd %xmm1, %xmm0
	andpd %xmm1, %xmm12
	andpd %xmm9, %xmm0
	andpd %xmm9, %xmm12
	andpd (%rax), %xmm0
	andpd (%rax), %xmm12
	andpd 8(%rsp), %xmm0
	andpd 8(%rsp), %xmm12
	andpd .LC0(%rip), %xmm0
	andpd .LC0(%rip), %xmm12
	andpd -8(%rbp,%rcx,4), %xmm0
	andpd -8(%rbp,%rcx,4), %xmm12
	andps %xmm1, %xmm0
	andps %xmm1, %xmm12
	andps %xmm9, %xmm0
	andps %xmm9, %xmm12
	andps (%rax), %xmm0
	andps (%rax), %xmm12
	andps 8(%rsp), %xmm0
	andps 8(%rsp), %xmm12
	andps .LC0(%rip), %xmm0
	andps .LC0(%rip), %xmm12
	andps -8(%rbp,%rcx,4), %xmm0
	andps -8(%rbp,%rcx,4), %xmm12
	andnpd %xmm1, %xmm0
	andnpd %xmm1, %xmm12
	andnpd %xmm9, %xmm0
	andnpd %xmm9, %xmm12
	andnpd (%rax), %xmm0
	andnpd (%rax), %xmm12
	andnpd 8(%rsp), %xmm0
	andnpd 8(%rsp), %xmm12
	andnpd .LC0(%rip), %xmm0
	andnpd .LC0(%rip), %xmm12
	andnpd -8(%rbp,%rcx,4), %xmm0
	andnpd -8(%rbp,%rcx,4), %xmm12
	andnps %xmm1, %xmm0
	andnps %xmm1, %xmm12
	andnps %xmm9, %xmm0
	andnps %xmm9, %xmm12
	andnps (%rax), %xmm0
	andnps (%rax), %xmm12
	andnps 8(%rsp), %xmm0
	andnps 8(%rsp), %xmm12
	andnps .LC0(%rip), %xmm0
	andnps .LC0(%rip), %xmm12
	andnps -8(%rbp,%rcx,4), %xmm0
	andnps -8(%rbp,%rcx,4), %xmm12
	orpd %xmm1, %xmm0
	orpd %xmm1, %xmm12
	orpd %xmm9, %xmm0
	orpd %xmm9, %xmm12
	orpd (%rax), %xmm0
	orpd (%rax), %xmm12
	orpd 8(%rsp), %xmm0
	orpd 8(%rsp), %xmm12
	orpd .LC0(%rip), %xmm0
	orpd .LC0(%rip), %xmm12
	orpd -8(%rbp,%rcx,4), %xmm0
	orpd -8(%rbp,%rcx,4), %xmm12
	orps %xmm1, %xmm0
	orps %xmm1, %xmm12
	orps %xmm9, %xmm0
	orps %xmm9, %xmm12
	orps (%rax), %xmm0
	orps (%rax), %xmm12
	orps 8(%rsp), %xmm0
	orps 8(%rsp), %xmm12
	orps .LC0(%rip), %xmm0
	orps .LC0(%rip), %xmm12
	orps -8(%rbp,%rcx,4), %xmm0
	orps -8(%rbp,%rcx,4), %xmm12
	maxsd %xmm1, %xmm0
	maxsd %xmm1, %xmm12
	maxsd %xmm9, %xmm0
	maxsd %xmm9, %xmm12
	maxsd (%rax), %xmm0
	maxsd (%rax), %xmm12
	maxsd 8(%rsp), %xmm0
	maxsd 8(%rsp), %xmm12
	maxsd .LC0(%rip), %xmm0
	maxsd .LC0(%rip), %xmm12
	maxsd -8(%rbp,%rcx,4), %xmm0
	maxsd -8(%rbp,%rcx,4), %xmm12
	maxss %xmm1, %xmm0
	maxss %xmm1, %xmm12
	maxss %xmm9, %xmm0
	maxss %xmm9, %xmm12
	maxss (%rax), %xmm0
	maxss (%rax), %xmm12
	maxss 8(%rsp), %xmm0
	maxss 8(%rsp), %xmm12
	maxss .LC0(%rip), %xmm0
	maxss .LC0(%rip), %xmm12
	maxss -8(%rbp,%rcx,4), %xmm0
	maxss -8(%rbp,%rcx,4), %xmm12
	minsd %xmm1, %xmm0
	minsd %xmm1, %xmm12
	minsd %xmm9, %xmm0
	minsd %xmm9, %xmm12
	minsd (%rax), %xmm0
	minsd (%rax), %xmm12
	minsd 8(%rsp), %xmm0
	minsd 8(%rsp), %xmm12
	minsd .LC0(%rip), %xmm0
	minsd .LC0(%rip), %xmm12
	minsd -8(%rbp,%rcx,4), %xmm0
	minsd -8(%rbp,%rcx,4), %xmm12
	minss %xmm1, %xmm0
	minss %xmm1, %xmm12
	minss %xmm9, %xmm0
	minss %xmm9, %xmm12
	minss (%rax), %xmm0
	minss (%rax), %xmm12
	minss 8(%rsp), %xmm0
	minss 8(%rsp), %xmm12
	minss .LC0(%rip), %xmm0
	minss .LC0(%rip), %xmm12
	minss -8(%rbp,%rcx,4), %xmm0
	minss -8(%rbp,%rcx,4), %xmm12
	addpd %xmm1, %xmm0
	addpd %xmm1, %xmm12
	addpd %xmm9, %xmm0
	addpd %xmm9, %xmm12
	addpd (%rax), %xmm0
	addpd (%rax), %xmm12
	addpd 8(%rsp), %xmm0
	addpd 8(%rsp), %xmm12
	addpd .LC0(%rip), %xmm0
	addpd .LC0(%rip), %xmm12
	addpd -8(%rbp,%rcx,4), %xmm0
	addpd -8(%rbp,%rcx,4), %xmm12
	addps %xmm1, %xmm0
	addps %xmm1, %xmm12
	addps %xmm9, %xmm0
	addps %xmm9, %xmm12
	addps (%rax), %xmm0
	addps (%rax), %xmm12
	addps 8(%rsp), %xmm0
	addps 8(%rsp), %xmm12
	addps .LC0(%rip), %xmm0
	addps .LC0(%rip), %xmm12
	addps -8(%rbp,%rcx,4), %xmm0
	addps -8(%rbp,%rcx,4), %xmm12
	subpd %xmm1, %xmm0
	subpd %xmm1, %xmm12
	subpd %xmm9, %xmm0
	subpd %xmm9, %xmm12
	subpd (%rax), %xmm0
	subpd (%rax), %xmm12
	subpd 8(%rsp), %xmm0
	subpd 8(%rsp), %xmm12
	subpd .LC0(%rip), %xmm0
	subpd .LC0(%rip), %xmm12
	subpd -8(%rbp,%rcx,4), %xmm0
	subpd -8(%rbp,%rcx,4), %xmm12
	subps %xmm1, %xmm0
	subps %xmm1, %xmm12
	subps %xmm9, %xmm0
	subps %xmm9, %xmm12
	subps (%rax), %xmm0
	subps (%rax), %xmm12
	subps 8(%rsp), %xmm0
	subps 8(%rsp), %xmm12
	subps .LC0(%rip), %xmm0
	subps .LC0(%rip), %xmm12
	subps -8(%rbp,%rcx,4), %xmm0
	subps -8(%rbp,%rcx,4), %xmm12
	mulpd %xmm1, %xmm0
	mulpd %xmm1, %xmm12
	mulpd %xmm9, %xmm0
	mulpd %xmm9, %xmm12
	mulpd (%rax), %xmm0
	mulpd (%rax), %xmm12
	mulpd 8(%rsp), %xmm0
	mulpd 8(%rsp), %xmm12
	mulpd .LC0(%rip), %xmm0
	mulpd .LC0(%rip), %xmm12
	mulpd -8(%rbp,%rcx,4), %xmm0
	mulpd -8(%rbp,%rcx,4), %xmm12
	mulps %xmm1, %xmm0
	mulps %xmm1, %xmm12
	mulps %xmm9, %xmm0
	mulps %xmm9, %xmm12
	mulps (%rax), %xmm0
	mulps (%rax), %xmm12
	mulps 8(%rsp), %xmm0
	mulps 8(%rsp), %xmm12
	mulps .LC0(%rip), %xmm0
	mulps .LC0(%rip), %xmm12
	mulps -8(%rbp,%rcx,4), %xmm0
	mulps -8(%rbp,%rcx,4), %xmm12
	divpd %xmm1, %xmm0
	divpd %xmm1, %xmm12
	divpd %xmm9, %xmm0
	divpd %xmm9, %xmm12
	divpd (%rax), %xmm0
	divpd (%rax), %xmm12
	divpd 8(%rsp), %xmm0
	divpd 8(%rsp), %xmm12
	divpd .LC0(%rip), %xmm0
	divpd .LC0(%rip), %xmm12
	divpd -8(%rbp,%rcx,4), %xmm0
	divpd -8(%rbp,%rcx,4), %xmm12
	divps %xmm1, %xmm0
	divps %xmm1, %xmm12
	divps %xmm9, %xmm0
	divps %xmm9, %xmm12
	divps (%rax), %xmm0
	divps (%rax), %xmm12
	divps 8(%rsp), %xmm0
	divps 8(%rsp), %xmm12
	divps .LC0(%rip), %xmm0
	divps .LC0(%rip), %xmm12
	divps -8(%rbp,%rcx,4), %xmm0
	divps -8(%rbp,%rcx,4), %xmm12
	unpcklpd %xmm1, %xmm0
	unpcklpd %xmm1, %xmm12
	unpcklpd %xmm9, %xmm0
	unpcklpd %xmm9, %xmm12
	unpcklpd (%rax), %xmm0
	unpcklpd (%rax), %xmm12
	unpcklpd 8(%rsp), %xmm0
	unpcklpd 8(%rsp), %xmm12
	unpcklpd .LC0(%rip), %xmm0
	unpcklpd .LC0(%rip), %xmm12
	unpcklpd -8(%rbp,%rcx,4), %xmm0
	unpcklpd -8(%rbp,%rcx,4), %xmm12
	unpcklps %xmm1, %xmm0
	unpcklps %xmm1, %xmm12
	unpcklps %xmm9, %xmm0
	unpcklps %xmm9, %xmm12
	unpcklps (%rax), %xmm0
	unpcklps (%rax), %xmm12
	unpcklps 8(%rsp), %xmm0
	unpcklps 8(%rsp), %xmm12
	unpcklps .LC0(%rip), %xmm0
	unpcklps .LC0(%rip), %xmm12
	unpcklps -8(%rbp,%rcx,4), %xmm0
	unpcklps -8(%rbp,%rcx,4), %xmm12
	unpckhpd %xmm1, %xmm0
	unpckhpd %xmm1, %xmm12
	unpckhpd %xmm9, %xmm0
	unpckhpd %xmm9, %xmm12
	unpckhpd (%rax), %xmm0
	unpckhpd (%rax), %xmm12
	unpckhpd 8(%rsp), %xmm0
	unpckhpd 8(%rsp), %xmm12
	unpckhpd .LC0(%rip), %xmm0
	unpckhpd .LC0(%rip), %xmm12
	unpckhpd -8(%rbp,%rcx,4), %xmm0
	unpckhpd -8(%rbp,%rcx,4), %xmm12
	movapd %xmm1, %xmm0
	movapd %xmm1, %xmm12
	movapd %xmm9, %xmm0
	movapd %xmm9, %xmm12
	movapd (%rax), %xmm0
	movapd (%rax), %xmm12
	movapd 8(%rsp), %xmm0
	movapd 8(%rsp), %xmm12
	movapd .LC0(%rip), %xmm0
	movapd .LC0(%rip), %xmm12
	movapd -8(%rbp,%rcx,4), %xmm0
	movapd -8(%rbp,%rcx,4), %xmm12
	movaps %xmm1, %xmm0
	movaps %xmm1, %xmm12
	movaps %xmm9, %xmm0
	movaps %xmm9, %xmm12
	movaps (%rax), %xmm0
	movaps (%rax), %xmm12
	movaps 8(%rsp), %xmm0
	movaps 8(%rsp), %xmm12
	movaps .LC0(%rip), %xmm0
	movaps .LC0(%rip), %xmm12
	movaps -8(%rbp,%rcx,4), %xmm0
	movaps -8(%rbp,%rcx,4), %xmm12
	movupd %xmm1, %xmm0
	movupd %xmm1, %xmm12
	movupd %xmm9, %xmm0
	movupd %xmm9, %xmm12
	movupd (%rax), %xmm0
	movupd (%rax), %xmm12
	movupd 8(%rsp), %xmm0
	movupd 8(%rsp), %xmm12
	movupd .LC0(%rip), %xmm0
	movupd .LC0(%rip), %xmm12
	movupd -8(%rbp,%rcx,4), %xmm0
	movupd -8(%rbp,%rcx,4), %xmm12
	movups %xmm1, %xmm0
	movups %xmm1, %xmm12
	movups %xmm9, %xmm0
	movups %xmm9, %xmm12
	movups (%rax), %xmm0
	movups (%rax), %xmm12
	movups 8(%rsp), %xmm0
	movups 8(%rsp), %xmm12
	movups .LC0(%rip), %xmm0
	movups .LC0(%rip), %xmm12
	movups -8(%rbp,%rcx,4), %xmm0
	movups -8(%rbp,%rcx,4), %xmm12
	movsd %xmm1, %xmm0
	movsd %xmm1, %xmm12
	movsd %xmm9, %xmm0
	movsd %xmm9, %xmm12
	movsd (%rax), %xmm0
	movsd (%rax), %xmm12
	movsd 8(%rsp), %xmm0
	movsd 8(%rsp), %xmm12
	movsd .LC0(%rip), %xmm0
	movsd .LC0(%rip), %xmm12
	movsd -8(%rbp,%rcx,4), %xmm0
	movsd -8(%rbp,%rcx,4), %xmm12
	movss %xmm1, %xmm0
	movss %xmm1, %xmm12
	movss %xmm9, %xmm0
	movss %xmm9, %xmm12
	movss (%rax), %xmm0
	movss (%rax), %xmm12
	movss 8(%rsp), %xmm0
	movss 8(%rsp), %xmm12
	movss .LC0(%rip), %xmm0
	movss .LC0(%rip), %xmm12
	movss -8(%rbp,%rcx,4), %xmm0
	movss -8(%rbp,%rcx,4), %xmm12
	cvtps2pd %xmm1, %xmm0
	cvtps2pd %xmm1, %xmm12
	cvtps2pd %xmm9, %xmm0
	cvtps2pd %xmm9, %xmm12
	cvtps2pd (%rax), %xmm0
	cvtps2pd (%rax), %xmm12
	cvtps2pd 8(%rsp), %xmm0
	cvtps2pd 8(%rsp), %xmm12
	cvtps2pd .LC0(%rip), %xmm0
	cvtps2pd .LC0(%rip), %xmm12
	cvtps2pd -8(%rbp,%rcx,4), %xmm0
	cvtps2pd -8(%rbp,%rcx,4), %xmm12
	cvtpd2ps %xmm1, %xmm0
	cvtpd2ps %xmm1, %xmm12
	cvtpd2ps %xmm9, %xmm0
	cvtpd2ps %xmm9, %xmm12
	cvtpd2ps (%rax), %xmm0
	cvtpd2ps (%rax), %xmm12
	cvtpd2ps 8(%rsp), %xmm0
	cvtpd2ps 8(%rsp), %xmm12
	cvtpd2ps .LC0(%rip), %xmm0
	cvtpd2ps .LC0(%rip), %xmm12
	cvtpd2ps -8(%rbp,%rcx,4), %xmm0
	cvtpd2ps -8(%rbp,%rcx,4), %xmm12
	cvtdq2pd %xmm1, %xmm0
	cvtdq2pd %xmm1, %xmm12
	cvtdq2pd %xmm9, %xmm0
	cvtdq2pd %xmm9, %xmm12
	cvtdq2pd (%rax), %xmm0
	cvtdq2pd (%rax), %xmm12
	cvtdq2pd 8(%rsp), %xmm0
	cvtdq2pd 8(%rsp), %xmm12
	cvtdq2pd .LC0(%rip), %xmm0
	cvtdq2pd .LC0(%rip), %xmm12
	cvtdq2pd -8(%rbp,%rcx,4), %xmm0
	cvtdq2pd -8(%rbp,%rcx,4), %xmm12
	cvtdq2ps %xmm1, %xmm0
	cvtdq2ps %xmm1, %xmm12
	cvtdq2ps %xmm9, %xmm0
	cvtdq2ps %xmm9, %xmm12
	cvtdq2ps (%rax), %xmm0
	cvtdq2ps (%rax), %xmm12
	cvtdq2ps 8(%rsp), %xmm0
	cvtdq2ps 8(%rsp), %xmm12
	cvtdq2ps .LC0(%rip), %xmm0
	cvtdq2ps .LC0(%rip), %xmm12
	cvtdq2ps -8(%rbp,%rcx,4), %xmm0
	cvtdq2ps -8(%rbp,%rcx,4), %xmm12
	cvttps2dq %xmm1, %xmm0
	cvttps2dq %xmm1, %xmm12
	cvttps2dq %xmm9, %xmm0
	cvttps2dq %xmm9, %xmm12
	cvttps2dq (%rax), %xmm0
	cvttps2dq (%rax), %xmm12
	cvttps2dq 8(%rsp), %xmm0
	cvttps2dq 8(%rsp), %xmm12
	cvttps2dq .LC0(%rip), %xmm0
	cvttps2dq .LC0(%rip), %xmm12
	cvttps2dq -8(%rbp,%rcx,4), %xmm0
	cvttps2dq -8(%rbp,%rcx,4), %xmm12
	movhlps %xmm1, %xmm0
	movhlps %xmm1, %xmm12
	movhlps %xmm9, %xmm0
	movhlps %xmm9, %xmm12
	movlhps %xmm1, %xmm0
	movlhps %xmm1, %xmm12
	movlhps %xmm9, %xmm0
	movlhps %xmm9, %xmm12
	movsd %xmm3, (%rax)
	movsd %xmm10, -16(%rbp)
	movsd %xmm1, glob(%rip)
	movss %xmm3, (%rax)
	movss %xmm10, -16(%rbp)
	movss %xmm1, glob(%rip)
	movapd %xmm3, (%rax)
	movapd %xmm10, -16(%rbp)
	movapd %xmm1, glob(%rip)
	movaps %xmm3, (%rax)
	movaps %xmm10, -16(%rbp)
	movaps %xmm1, glob(%rip)
	movups %xmm3, (%rax)
	movups %xmm10, -16(%rbp)
	movups %xmm1, glob(%rip)
	movupd %xmm3, (%rax)
	movupd %xmm10, -16(%rbp)
	movupd %xmm1, glob(%rip)
	cvtsi2sdl %eax, %xmm0
	cvtsi2ssl %eax, %xmm0
	cvtsi2sdl %r9d, %xmm0
	cvtsi2ssl %r9d, %xmm0
	cvtsi2sdl (%rax), %xmm0
	cvtsi2ssl (%rax), %xmm0
	cvtsi2sdq %rax, %xmm1
	cvtsi2ssq %rax, %xmm1
	cvtsi2sdq %r9, %xmm1
	cvtsi2ssq %r9, %xmm1
	cvtsi2sdq (%rax), %xmm1
	cvtsi2ssq (%rax), %xmm1
	cvttsd2si %xmm0, %eax
	cvttsd2si %xmm0, %r10d
	cvttsd2si %xmm0, %rax
	cvttsd2si %xmm0, %r11
	cvttsd2si %xmm9, %eax
	cvttsd2si %xmm9, %r10d
	cvttsd2si %xmm9, %rax
	cvttsd2si %xmm9, %r11
	cvttsd2si (%rax), %eax
	cvttsd2si (%rax), %r10d
	cvttsd2siq (%rax), %rax
	cvttsd2siq (%rax), %r11
	cvttss2si %xmm0, %eax
	cvttss2si %xmm0, %r10d
	cvttss2si %xmm0, %rax
	cvttss2si %xmm0, %r11
	cvttss2si %xmm9, %eax
	cvttss2si %xmm9, %r10d
	cvttss2si %xmm9, %rax
	cvttss2si %xmm9, %r11
	cvttss2si (%rax), %eax
	cvttss2si (%rax), %r10d
	cvttss2siq (%rax), %rax
	cvttss2siq (%rax), %r11
	cvtsd2si %xmm0, %eax
	cvtsd2si %xmm0, %r10d
	cvtsd2si %xmm0, %rax
	cvtsd2si %xmm0, %r11
	cvtsd2si %xmm9, %eax
	cvtsd2si %xmm9, %r10d
	cvtsd2si %xmm9, %rax
	cvtsd2si %xmm9, %r11
	cvtsd2si (%rax), %eax
	cvtsd2si (%rax), %r10d
	cvtsd2siq (%rax), %rax
	cvtsd2siq (%rax), %r11
	cvtss2si %xmm0, %eax
	cvtss2si %xmm0, %r10d
	cvtss2si %xmm0, %rax
	cvtss2si %xmm0, %r11
	cvtss2si %xmm9, %eax
	cvtss2si %xmm9, %r10d
	cvtss2si %xmm9, %rax
	cvtss2si %xmm9, %r11
	cvtss2si (%rax), %eax
	cvtss2si (%rax), %r10d
	cvtss2siq (%rax), %rax
	cvtss2siq (%rax), %r11
	movd %xmm0, %eax
	movd %eax, %xmm1
	movq %xmm0, %rax
	movq %rax, %xmm2
	movq %xmm1, %xmm2
	movq (%rax), %xmm3
	movq %xmm4, (%rax)
	movmskpd %xmm1, %eax
	movmskps %xmm2, %eax
	shufps $0x1b, %xmm1, %xmm0
	shufpd $1, %xmm1, %xmm0
	pshufd $0, %xmm1, %xmm0
	punpckldq %xmm1, %xmm0
	cvtsi2sd %eax, %xmm0
	cvtsi2sdq %rax, %xmm0
	call	ext_fn@PLT
	jmp	ext_fn@PLT
	call	h@PLT
	movq	ext_var@GOTPCREL(%rip), %rax
	movq	ext_var@GOTPCREL(%rip), %r11
	movl	ext_var@GOTPCREL(%rip), %eax
	movq	gvar@GOTPCREL(%rip), %rdx
	addq	ext_var@GOTPCREL(%rip), %rax
	jne	ext_fn@PLT
	ret
	.section .rodata
.LC0:	.quad 0
	.data
	.globl glob
glob:	.quad 0,0
	.globl gvar
gvar:	.quad 1
