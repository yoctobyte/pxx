---
title: "C: a block-scope `extern int (**ops_p)(void *);` was undeclared"
status: done
owner: claude-dupwt
area: c-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13, reported by a Nodisx session through pxx (blocks rumpnic at Rainyday 9a00279). CHoistBlockScopeExterns registers a block-scope extern object at file scope when the file does not declare it, but skipped any declarator with a parenthesis (taken for a prototype), so a pointer to functions or to an array declared only at block scope was 'undeclared identifier'. `( * ... name )` followed by a parameter list or a bound is now read as the object's declarator, its parameter list skipped whole. Test: test/c_block_scope_extern_with_no_file_scope_declaration.c gains ops_p and rowp (run, and UND in the -dNO_DEFINITIONS object)."
---
