# SSE compares with a predicate: cmpss/cmpsd/cmpps/cmppd $imm, and the
# pseudo-ops cmp<eq|lt|le|unord|neq|nlt|nle|ord><ss|sd|ps|pd> g++ 4.7.4
# writes; .text equals gas's (feature-nodisx-gcc-4-7-4-built-by-pxx)
	.text
	cmpeqss %xmm1, %xmm0
	cmpeqss %xmm9, %xmm12
	cmpeqsd %xmm1, %xmm0
	cmpeqsd %xmm9, %xmm12
	cmpeqps %xmm1, %xmm0
	cmpeqps %xmm9, %xmm12
	cmpeqpd %xmm1, %xmm0
	cmpeqpd %xmm9, %xmm12
	cmpltss %xmm1, %xmm0
	cmpltss %xmm9, %xmm12
	cmpltsd %xmm1, %xmm0
	cmpltsd %xmm9, %xmm12
	cmpltps %xmm1, %xmm0
	cmpltps %xmm9, %xmm12
	cmpltpd %xmm1, %xmm0
	cmpltpd %xmm9, %xmm12
	cmpless %xmm1, %xmm0
	cmpless %xmm9, %xmm12
	cmplesd %xmm1, %xmm0
	cmplesd %xmm9, %xmm12
	cmpleps %xmm1, %xmm0
	cmpleps %xmm9, %xmm12
	cmplepd %xmm1, %xmm0
	cmplepd %xmm9, %xmm12
	cmpunordss %xmm1, %xmm0
	cmpunordss %xmm9, %xmm12
	cmpunordsd %xmm1, %xmm0
	cmpunordsd %xmm9, %xmm12
	cmpunordps %xmm1, %xmm0
	cmpunordps %xmm9, %xmm12
	cmpunordpd %xmm1, %xmm0
	cmpunordpd %xmm9, %xmm12
	cmpneqss %xmm1, %xmm0
	cmpneqss %xmm9, %xmm12
	cmpneqsd %xmm1, %xmm0
	cmpneqsd %xmm9, %xmm12
	cmpneqps %xmm1, %xmm0
	cmpneqps %xmm9, %xmm12
	cmpneqpd %xmm1, %xmm0
	cmpneqpd %xmm9, %xmm12
	cmpnltss %xmm1, %xmm0
	cmpnltss %xmm9, %xmm12
	cmpnltsd %xmm1, %xmm0
	cmpnltsd %xmm9, %xmm12
	cmpnltps %xmm1, %xmm0
	cmpnltps %xmm9, %xmm12
	cmpnltpd %xmm1, %xmm0
	cmpnltpd %xmm9, %xmm12
	cmpnless %xmm1, %xmm0
	cmpnless %xmm9, %xmm12
	cmpnlesd %xmm1, %xmm0
	cmpnlesd %xmm9, %xmm12
	cmpnleps %xmm1, %xmm0
	cmpnleps %xmm9, %xmm12
	cmpnlepd %xmm1, %xmm0
	cmpnlepd %xmm9, %xmm12
	cmpordss %xmm1, %xmm0
	cmpordss %xmm9, %xmm12
	cmpordsd %xmm1, %xmm0
	cmpordsd %xmm9, %xmm12
	cmpordps %xmm1, %xmm0
	cmpordps %xmm9, %xmm12
	cmpordpd %xmm1, %xmm0
	cmpordpd %xmm9, %xmm12
	cmpss $5, %xmm2, %xmm3
	cmpps $2, %xmm2, %xmm11
	cmpsd $1, %xmm4, %xmm5
	cmppd $7, %xmm6, %xmm7
	cmpltss 8(%rsp), %xmm0
	cmpeqpd (%rax,%rcx,8), %xmm2
