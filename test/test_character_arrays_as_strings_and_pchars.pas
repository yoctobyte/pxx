{ Field, row, p^, Format. }
{$mode objfpc}{$H+}
uses SysUtils;
type TR = record C: array[0..7] of Char; Rows: array[0..1, 0..3] of Char; P: ^TR; B: array[0..3] of Byte; end; TT = array[0..7] of Char; PT = ^TT;
procedure S(const x: string); begin WriteLn('[', x, ']', Length(x)); end;
procedure O(const x: string); overload; begin WriteLn('s', x); end; procedure O(i: Integer); overload; begin WriteLn('i', i); end;
procedure Raw(const x); begin WriteLn('raw ', PByte(@x)^); end; procedure Ptr(p: Pointer); begin WriteLn(p <> nil); end; procedure PC(p: PChar); begin WriteLn(StrLen(p)); end;
var r: TR; t: TT; p: PT; q: ^TR; m: array[0..1] of TT; s1: string;
begin
  r := Default(TR); r.C := 'abc'; t := 'defg'; p := @t; q := @r; m[1] := 'xy'; r.B[0] := 7;
  S(r.C); S(t); S(p^); S(q^.C); S(m[1]); O(r.C); O(p^); O(m[1]); O(r.C[0]); Raw(r.C); Raw(r.B); Ptr(@r.C); PC(r.C); PC(p^); WriteLn(UpperCase(r.C), Trim(p^), Pos('c', r.C), StrToIntDef(r.C, 5));
  s1 := r.C; WriteLn(s1, Length(r.C), Copy(r.C, 2, 1), Copy(p^, 1, 2), Concat(s1, r.C, '!'), Format('%s|%s', [r.C, s1]));
end.
