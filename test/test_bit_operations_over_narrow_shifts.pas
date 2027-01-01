program test_bit_operations_over_narrow_shifts; {$mode objfpc} uses sysutils; var c, d: LongWord; w: Word; b: Byte; i: Integer; n: Int64; q: QWord;
function rol(x: LongWord; k: Integer): LongWord; begin result := (x shl k) or (x shr (32 - k)); end;
function swp(x: LongWord): LongWord; begin result := (x shl 24) or (x shr 24) or ((x shr 8) and $FF00) or ((x shl 8) and $FF0000); end;
function swp2(x: LongWord): Int64; begin result := LongWord((x shl 24) or (x shr 24) or ((x shr 8) and $FF00) or ((x shl 8) and $FF0000)); end;
function h(const s: string): LongWord; var k: Integer; begin result := 5381; for k := 1 to length(s) do result := ((result shl 5) + result) xor ord(s[k]); end;
function crc(x: LongWord): LongWord; var k: Integer; begin result := x; for k := 1 to 8 do if result and 1 <> 0 then result := (result shr 1) xor $EDB88320 else result := result shr 1; end;
function xs(x: LongWord): LongWord; begin x := x xor (x shl 13); x := x xor (x shr 17); x := x xor (x shl 5); result := x; end;
begin c := $12345678; d := $9ABCDEF0; w := $1234; b := $85; i := -2; n := rol(c, 8); writeln(n, ' ', rol(d, 4), ' ', swp(c), ' ', swp(d), ' ', swp2(d), ' ', h('hello world'), ' ', crc(c), ' ', crc(d), ' ', xs(c), ' ', xs(xs(d)));
c := (d shl 8) or b; writeln(c); d := (c shl 4) xor (c shr 28); writeln(d); w := (w shl 8) or (w shr 8); writeln(w); b := (b shl 1) or (b shr 7); writeln(b); i := (w shl 8) or b; writeln(i); i := (w shr 8) and 255 - 300; writeln(i); 
if ((w shr 8) or b) - 70000 < 0 then write('neg ') else write('pos '); if ((w shr 8) and 15) > i then write('gt ') else write('le '); if (b shr 1) or (w shr 9) > -1 then write('gt ') else write('le '); writeln(i * ((w shr 4) and 15) ,' ', i * ((w shr 4) or (b shr 2)), ' ', inttostr(((w shr 4) xor b) - 9999), ' ', -((w shr 4) or 1), ' ', not ((w shr 4) or (b shr 1)));
q := QWord(-5); writeln(q > ((w shr 1) or (b shr 1)), ' ', q > ((w shr 1) and i), ' ', ((w shl 3) or b) div 7 - 100000, ' ', ((w shl 3) or (b shl 1)) mod 7 - 9, ' ', c > ((w shl 3) or b), ' ', ((w shl 3) or b) - c); end.
