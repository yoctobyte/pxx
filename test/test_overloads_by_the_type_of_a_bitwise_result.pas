{ 32 bits stay 32 bits }
{$mode objfpc}
procedure T(x: LongInt); overload; begin WriteLn('LongInt'); end;
procedure T(x: LongWord); overload; begin WriteLn('LongWord'); end;
procedure T(x: Int64); overload; begin WriteLn('Int64'); end;
procedure T(x: QWord); overload; begin WriteLn('QWord'); end;
function Swap(x: LongWord): LongWord; overload; begin Swap := (x shl 24) or (x shr 24) or ((x shr 8) and $FF00) or ((x shl 8) and $FF0000); end;
function Swap(x: Int64): Int64; overload; begin Swap := -1; end;
var c: LongWord = $12345678; i: LongInt = 5; b: Byte = 7; w: Word = 9; l: Int64 = 1; q: QWord = 1;
begin
  T(c xor $FFFFFFFF); T(c and $FF); T(c and i); T(c xor c); T(i and 3); T(i xor i); T(b and i); T(w and 1); T(l xor 1); T(q and q); T(c or $80000000);
  WriteLn(Swap(c xor $FFFFFFFF)); WriteLn(Swap(c and $FFFF));
end.
