/* __x86_indirect_thunk_<reg>, each counting its calls in thunk_calls */
.globl __x86_indirect_thunk_r11, __x86_indirect_thunk_rax
__x86_indirect_thunk_r11: incq thunk_calls(%rip)
 call 1f
2: pause
 lfence
 jmp 2b
1: mov %r11,(%rsp)
 ret
__x86_indirect_thunk_rax: incq thunk_calls(%rip)
 call 1f
2: pause
 lfence
 jmp 2b
1: mov %rax,(%rsp)
 ret
.section .note.GNU-stack,"",@progbits
