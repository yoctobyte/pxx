{ RTL additions; ReallocMem as a function; PPPChar }
{$mode objfpc}{$H+}
uses SysUtils, Classes, dynlibs, errors, initc, sockets;
type TF = record s: Cardinal; w: Word; end;
procedure LEtoN(var f: TF); overload; begin f.s := LEtoN(f.s); f.w := BEtoN(f.w); end;
function G(out x: TGuid): Integer; begin FillChar(x, 16, 1); G := 0; end;
const L = 'lib' + 'x.' + SharedSuffix;
var s: TStringStream; f: TF; p: Pointer; a: array[0..1] of PByte; q: PPPChar; q2: PPChar; q1: PChar; x: TGuid; i: Integer; u: TUnixSockAddr;
begin
  s := TStringStream.Create('ab', CP_UTF8); WriteLn(s.DataString, s.Size); s.Free; f.s := 5; f.w := 258; LEtoN(f); WriteLn(f.s, ' ', f.w); f.w := 1; LEtoN(f); WriteLn(f.w);
  p := nil; p := ReAllocMem(p, 8); PInt64(p)^ := 77; WriteLn(ReAllocMem(p, 64) = p, PInt64(p)^); FreeMem(p); a[1] := nil; for i := 1 to 3 do begin ReAllocMem(a[1], i * 100); a[1][i] := i; end; WriteLn(a[1][1], a[1][2], a[1][3], PByte(ReAllocMem(a[1], 50))[2]); FreeMem(a[1]);
  q1 := #97#98; q2 := @q1; q := @q2; WriteLn(q^^, q^^[1], q^^^); WriteLn(L); OnCreateGUID := @G; CreateGUID(x); WriteLn(GUIDToString(x)); WriteLn(StrError(2)); cerrno := 13; WriteLn(cerrno, clib, NoAddress.s_addr, SizeOf(u), SizeOf(f));
end.
