---
summary: "C: __DATE__, __TIME__, __BASE_FILE__ were null pointers and __DBL_MAX__, __FLT_EPSILON__ and the other limits 0, without a message"
type: bug
prio: 60
track: C
status: done
---
# Predefined limits and dates were zero

Also in v458: names gcc predefines and we did not read as 0. Now defined: __DATE__ and __TIME__ (UTC, or
SOURCE_DATE_EPOCH), __BASE_FILE__, __FILE_NAME__, the __FLT_, __DBL_ and __LDBL_ families, __DECIMAL_DIG__,
__FLT_RADIX__, __FLT_EVAL_METHOD__, __FINITE_MATH_ONLY__, __FLOAT_WORD_ORDER__, __ORDER_PDP_ENDIAN__, __STDC_UTF_16__,
__STDC_UTF_32__, __USER_LABEL_PREFIX__, __REGISTER_PREFIX__, __VERSION__. `__linux__` and the like are `1`, not `01`.
Not defined, so refused: __TIMESTAMP__, the _FloatN and decimal families. Test: `c_predefined_limits_and_dates`.
