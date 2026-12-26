# `.set NAME, SYM` and `NAME = SYM` take SYM's type and size when NAME has
# none, also when SYM's .type and .size come after the alias, and through
# an alias of an alias (Linux's head_64.S: `.set __pi_phys_base, phys_base`).
# An alias with an offset takes them too (gas). An alias written above its
# label was left out of the symbol table (global, it vanished).
# feature-nodisx-linux-recipe
	.globl	alias_early, alias_late, alias_chain, alias_off
	.set	alias_early, early
	.data
	.globl	early
	.type	early, @object
	.size	early, 8
early:	.quad	1
	.set	alias_late, late
late:	.quad	2, 3
	.type	late, @object
	.size	late, 16
	alias_chain = alias_late
	.set	alias_off, late + 8
	.text
	.globl	fn
	.type	fn, @function
fn:	ret
	.size	fn, . - fn
	.globl	fn_alias
	fn_alias = fn
