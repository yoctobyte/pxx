{ __builtin_bswap32 and friends in the inline functions of an imported header,
  with and without <stdlib.h>.
  bug-c-header-import-sdl-endian-bswap32-refused-as-dynamic-import }
program test_an_imported_header_uses_the_bit_builtins;
uses c_import_bits_a in 'c_import_bits_a.h', c_import_bits_b in 'c_import_bits_b.h', c_import_bits_c in 'c_import_bits_c.h';
begin
  WriteLn(HexStr(Swap32a($11223344), 8), ' ', Lz(16), ' ', HexStr(Int64(Swap64b($1122334455667788)), 16),
          ' ', Pop(255), ' ', HexStr(Swap16c($1234), 4));
end.
