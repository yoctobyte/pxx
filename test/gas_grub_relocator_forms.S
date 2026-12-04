/* GRUB's lib/i386/relocator{32,64}.S forms (pxx2's GRUB 2.14 census),
   compared byte for byte with gcc -c's .text (forms with ONE encoding: gas
   picks the short accumulator and shift-by-one forms where pxx does not):
   - a macro expansion right after `*` (`#define RAX %rax`, `jmp *RAX`): the
     preprocessor's no-paste byte was left in the line;
   - `(%rsi, 1)`: a scale with no index register;
   - `ljmp *mem` / `lcall *mem`, the indirect far forms (FF /5, FF /3);
   - `inb $port` / `outb $port` with the accumulator implied;
   - a byte ALU op with an immediate got an empty REX (40), which under
     .code32 is `inc %eax`.
   bug-gas-the-no-paste-byte-is-left-in-asm-source,
   bug-gas-indirect-ljmp-and-a-scale-with-no-index,
   bug-asm-a-byte-alu-immediate-gets-a-spurious-rex */
#define RAX %rax
#define RSI %rsi
	.text
	.globl	grub_forms
grub_forms:
L_base:
	mov	RAX, RSI
	jmp	*RAX
	call	*RAX
L_cont0:
	lea	(L_cont1 - L_base) (RSI, 1), RAX
	movl	%eax, (L_cont1 - L_base) (RSI, 1)
	mov	RAX, (L_cont0 - L_base) (RSI, 1)
	lgdt	(L_cont0 - L_base) (RSI, 1)
	ljmp	*(L_cont1 - L_base) (RSI, 1)
	ljmp	*8(%rax)
	lcall	*16(%r9)
	inb	$0x92
	outb	$0x92
	outb	%al, $0x80
	andb	$(~0x03), %cl
	andb	$2, %bl
	xorb	$2, %dl
	subb	$2, %sil
	shlb	$3, %al
	notb	%al
	mulb	%bl
	andb	$3, (%rsi)
L_cont1:
	.code32
	andb	$(~0x03), %dl
	orb	$2, %cl
	xorb	$1, %bl
	ljmp	*(%esi)
	lcall	*4(%eax)
	inb	$0x92
	outb	$0x92
	ret
