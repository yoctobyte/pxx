# bug: llvm YAMLParser.cpp:731 `std::string (2 - HexStr.size (), '0')` -- no viable function for `basic_string`

In llvm::yaml::escape:

    std::string HexStr = utohexstr(*i);
    EscapedInput += "\\x" + std::string(2 - HexStr.size(), '0') + HexStr;

The full unit fails there ("no viable function for a call to
`basic_string` (at `std`)", on master 2871eccbf4 plus the queued batch).
Not reproduced in isolation:
- the same lines with <string> alone compile and run;
- with llvm/ADT/StringExtras.h and the function in namespace llvm::yaml they compile;
- with every #include of YAMLParser.cpp, then lines 1..241 or 1..576 of the file, then escape(): the line passes (a later, unrelated "encodeUTF8 not declared" from the cut);
- lines 1..702 plus escape(): a different first error, STLExtras.h:2156 "no viable function for a call to `adl_begin`".

So it depends on context after escape(), or on the order sema meets
things. Next step: an automatic reduction (each compile is about a
minute), or a sema trace of the candidate list at 731.
