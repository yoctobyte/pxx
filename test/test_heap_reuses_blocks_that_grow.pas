{$mode objfpc}{$H+}
program test_heap_reuses_blocks_that_grow;
{ a string, an array and a block that grow step by step: each step's block has to
  fit one freed before it. Kept at their exact sizes none did, and this took
  several times the memory asked for here }
type TBytes2 = array of Byte;
var s, t: string; a, b: TBytes2; p, q: PByte; i, n: Integer;
begin
  for i := 1 to 9000 do begin t := s + 'eighteen characters'; s := t; t := ''; end;
  WriteLn(Length(s));
  for i := 1 to 9000 do begin SetLength(b, i * 17); b[i * 17 - 1] := i and 255; if i > 1 then b[0] := a[0] + 1; a := b; b := nil; end;
  WriteLn(Length(a), ' ', a[0], ' ', a[High(a)]);
  p := nil; n := 0;
  for i := 1 to 9000 do begin GetMem(q, n + 19); if n > 0 then Move(p^, q^, n); FillChar(q[n], 19, i and 127); if p <> nil then FreeMem(p); p := q; n := n + 19; end;
  WriteLn(n, ' ', p[0], ' ', p[n div 2], ' ', p[n - 1]);
  FreeMem(p);
  WriteLn(GetFPCHeapStatus.CurrHeapSize < 400 * 1024 * 1024);
end.
