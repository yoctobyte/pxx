program test_heap_large_classes_and_realloc;
{ random GetMem/ReallocMem/FreeMem from 1 byte to 64 KB, every block checked
  against its pattern; the zero contract; doubling at the heap end.
  perf-heap-large-blocks-first-fit-without-split-or-coalesce }
const N = 1000; ROUNDS = 30000;
var
  P: array[0..N-1] of PByte;
  S: array[0..N-1] of Integer;
  T: array[0..N-1] of Byte;
  seed: QWord;
  r, k, i, ns, bad: Integer;
  q: PByte;
  big: PByte; bs: Integer;
function Rnd(m: Integer): Integer;
begin
  seed := seed * 6364136223846793005 + 1442695040888963407;
  Result := Integer((seed shr 33) mod QWord(m));
end;
function RSize: Integer;
begin
  case Rnd(4) of
    0: Result := 1 + Rnd(64);
    1: Result := 1 + Rnd(600);
    2: Result := 500 + Rnd(5000);
  else Result := 4000 + Rnd(60000);
  end;
end;
procedure Check(k: Integer);
var i: Integer;
begin
  for i := 0 to S[k] - 1 do
    if P[k][i] <> Byte(T[k] + i) then begin Inc(bad); Exit; end;
end;
procedure Fill(k, from: Integer);
var i: Integer;
begin
  for i := from to S[k] - 1 do P[k][i] := Byte(T[k] + i);
end;
begin
  seed := 12345; bad := 0;
  for k := 0 to N - 1 do begin P[k] := nil; S[k] := 0; end;
  for r := 1 to ROUNDS do
  begin
    k := Rnd(N);
    if P[k] = nil then
    begin
      S[k] := RSize; T[k] := Byte(Rnd(256));
      GetMem(P[k], S[k]);
      Fill(k, 0);
    end
    else
    begin
      Check(k);
      case Rnd(3) of
        0: begin FreeMem(P[k]); P[k] := nil; S[k] := 0; end;
        1: begin ns := RSize; if ns < S[k] then S[k] := ns else begin ReallocMem(P[k], ns); i := S[k]; S[k] := ns; Fill(k, i); end; end;
      else if S[k] > 200000 then begin FreeMem(P[k]); P[k] := nil; S[k] := 0; end
      else begin ns := S[k] * 2 + 1; ReallocMem(P[k], ns); i := S[k]; S[k] := ns; Fill(k, i); end;
      end;
    end;
  end;
  for k := 0 to N - 1 do if P[k] <> nil then begin Check(k); FreeMem(P[k]); end;
  { zero contract: New-ish memory from AllocMem and grown tails via SetLength }
  q := AllocMem(100000);
  for i := 0 to 99999 do if q[i] <> 0 then begin Inc(bad); Break; end;
  FreeMem(q);
  { doubling at the end of the heap }
  big := nil; bs := 16;
  GetMem(big, bs);
  for i := 0 to bs - 1 do big[i] := Byte(i);
  while bs < 4 * 1024 * 1024 do
  begin
    ReallocMem(big, bs * 2);
    for i := 0 to bs - 1 do if big[i] <> Byte(i) then begin Inc(bad); Break; end;
    for i := bs to 2 * bs - 1 do big[i] := Byte(i);
    bs := bs * 2;
  end;
  FreeMem(big);
  WriteLn('bad=', bad);
end.
