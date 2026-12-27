# C++ (llvm InstrRefLDVTest): the C stage meets an assignment it cannot lower

Found by llvm census 4 (2026-12-27), unittests/CodeGen/InstrRefLDVTest.cpp:

    pascal26:13859: error: IR_UNSUPPORTED: frontend could not lower AST node (kind 12) — a frontend gap, would miscompile

Kind 12 is AN_ASSIGN (defs.inc): the C++ front end emits an assignment in an
expression or address position the C stage's IR lowering has no case for (an
assignment's result used as an lvalue or a struct value, likely). The line
number is the lexer's after `# line` markers, so it does not point into the
dump. The C (`--dump-cpp`, 77k lines) is saved as
wip/instrrefldvtest-dump.c in ~/.claude/projects/-home-neo-pxx/scripts;
compiling it alone with pxx -c gives the same error (line 14452).

Next step: bisect the dump (drop function bodies) to the one statement, then
decide whether the C++ emitter should not write it or the C front should lower
it.
