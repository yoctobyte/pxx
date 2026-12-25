---
track: N
prio: 45
type: bug
status: done
owner: ""
---

# What the test set does differently without static type proofs

`tools/nilpy_two_ways.py` compiles each test_nilpy_* with `--no-type-inference`
and compares with its .expected. 25 of about 1000 differ (2026-12-23, job
20261223-155900-07c9 on seven). Each is a bug in the fallback path, which a
program reaches without the switch as soon as a proof fails for it. Groups:

- an override with another result type in a class laid out late is refused
- a generator method on a receiver of unknown type is refused
- operands and `elif` conditions with variants (`operands_run_left_to_right_3/4`): wrong value, look at these first

Re-run: `python3 tools/nilpy_two_ways.py --jobs 12 [NAME-PART]` (seven).

    CFAIL test_nilpy_a_class_attribute_does_not_shadow_a_module_global pascal26:47: error: undefined variable (ONLYCLS)
    DIFF test_nilpy_a_construction_or_result_as_a_dunder_receiver_is_released line 3: '5 y y', want '5 y n'
    DIFF test_nilpy_a_field_takes_the_type_of_every_store line 2: 's 0 2.5', want 's 0 0'
    CFAIL test_nilpy_a_generator_takes_its_defaults_and_a_generator_method_is_a_value pascal26:63: error: Nil Python: .items() is a generator method, and calling one on a receiver of unknown type is not support
    DIFF test_nilpy_a_method_of_a_call_result_binds_keywords_by_name line 13: '<end>', want "(4, 3) ('Q', 4, 3)"; Unhandled exception: AttributeError: 'Q' object has no attribute 'st'
    DIFF test_nilpy_a_method_only_a_subclass_has line 5: '<end>', want "('Q', 1, 2)"
    DIFF test_nilpy_a_star_unpack_in_a_with_header line 4: '   body 15', want '   __enter__ A'
    CFAIL test_nilpy_a_subclass_of_a_multiply_inheriting_class_is_laid_out_after_it pascal26:33: error: Nil Python: dd overrides D.dd with a different result type, in a class laid out after its base was compile
    DIFF test_nilpy_an_operator_on_a_class_parameter_types_the_callees_parameter line 1: '<end>', want 'V(4.0) V(14.5)'; Unhandled exception: TypeError: expected a number, got NoneType
    DIFF test_nilpy_an_unannotated_override_of_a_pascal_virtual line 1: '<end>', want 'False'
    CFAIL test_nilpy_class_named_after_its_py_module_base pascal26:30: error: Nil Python: go overrides Filter.go with a different result type, in a class laid out after its base was compiled (the base is in an 
    CFAIL test_nilpy_diamond_whose_ancestry_is_on_the_parent_chain pascal26:80: error: Nil Python: base overrides A.base with a different result type, in a class laid out after its base was compiled (the base i
    DIFF test_nilpy_matmul_dunder line 3: '', want '107'
    DIFF test_nilpy_operands_run_left_to_right_3 line 6: 'cmp False', want 'cmp True'
    DIFF test_nilpy_operands_run_left_to_right_4 line 1: '<end>', want 'elif'; Unhandled exception: IndexError: list index out of range
    DIFF test_nilpy_pyeval_fatal_diagnostics_are_catchable line 5: 'arity too large  -> no exception', want 'arity too large  -> TypeError'
    DIFF test_nilpy_str_method_vs_pascal_string_helper line 5: '<end>', want 'hi'; Unhandled exception: AttributeError: 'str' object has no attribute 'Trim'
    DIFF test_nilpy_subscript_store_on_a_call_result line 13: 'read-only receiver refused: object does not support item assignment', want "read-only receiver refused: 'RO' object does not support item assignmen
    DIFF test_nilpy_the_functools_shim_matches_cpython line 10: '<end>', want "['a', 'bb', 'ccc']"
    CFAIL test_nilpy_typevar_and_newtype pascal26:105: error: Nil Python: read overrides Reader.read with a different result type, in a class laid out after its base was compiled (the base is in an imported mod
    CFAIL test_nilpy_a_from_imported_class_beats_a_same_named_one pascal26:1: error: Nil Python: size overrides Trie.size with a different result type, in a class laid out after its base was compiled (the base 

## 2026-12-23: the first five fixed

Both were wrong in plain programs too: `self.TABLE[i]` in a class that is also
held as a value (`REGISTRY = [T]`) read the table's address, and
`for n in range(..)` over a parameter `n` crashed or wrote to the caller's
variable.

Also fixed the same day, each wrong in plain programs with an untyped operand:
`l[f()] += 1` ran f twice (read one element, stored another); `o.x = [f()]` ran
f twice; `f() == [g()]` ran g first, and so did the first element of a tuple; an
override's own str default for a parameter that is a variant printed garbage; an
override changing the result type in a class with several bases was refused.

## 2026-12-23, second batch

Each was wrong in plain programs with an operand or receiver nobody typed:

- `& | ^ << >>` of two user objects took their addresses as integers; `3 - obj`
  without a reflected method did not raise; `a < b` threw away a result that is
  no bool; a mirrored comparison (`__gt__` for `<`) was not asked.
- `struct.pack(fmt, *vals)` with an untyped `fmt`.
- `plain = two`, `lam = lambda self, x: ..` and `x = staticmethod(two)` in a class
  body did not bind as methods.
- TypeErrors of a subscript, a store and a deletion name the type; a tuple
  element could be stored to and deleted, a set could be stored to.
- Generator methods: called or bound through a receiver nobody typed; declared
  below the method that calls them (crash); overridden and called through
  `self` (ran the base's); overridden with another signature (crash);
  `super().gen()`, `super().__iter__()`; a def returning one's result (was bool).
  The token pass puts an ordinary method beside each (compiler/pysub.inc,
  PySubGenMethods).
- `for x in o.items()` over an iterator a method returned: in a generator it
  stopped after one element, at module level the next loop saw an empty one
  (pylib pyiter_own).
- `for pair in enumerate(xs)` with one target was refused.

## Fixed 2026-12-25

commit PENDING-COMMIT. Wrong in plain programs too:

- an override of a virtual of a Pascal unit (io's `readable`) returned a boxed
  value into a slot that is called for a Boolean: `gzip.open(b, "wb").readable()`
  was True on a receiver nobody typed.
- enumerate, zip and map over an iterator that a call of unknown type returned
  released it twice.
- `k = len`, `m = max` and `f = staticmethod(..)` in a class body.
- `f()[1:2, 3]`: a tuple key with slices after a call, a subscript or a display.
- `del b[0]` on a bytearray nobody typed; hasattr of the dict views.

Accepted: `ONLYCLS` read before its class exists is refused at compile time,
an `h.wide(..)` with too many arguments has no run-time check, `.Trim` is no
Python method.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
