{ Old style: PPNode walks, a queue with a tail pointer, matrices, PString, PByteArray. }
{$mode objfpc}{$H+}
{ linked structures, old style }
type PNode = ^TNode; TNode = record Key: Integer; Data: string; L, R: PNode; end; PPNode = ^PNode; TList = record Head: PNode; Tail: PPNode; end;
 PMat = ^TMat; TMat = array[0..3, 0..3] of Double; PRow = ^TRow; TRow = array[0..3] of Double; TProc = procedure(n: PNode; d: Integer); PStr = ^string; PB = ^TB; TB = array[0..MaxInt div 4] of Byte;
var root: PNode; l: TList; m: PMat; i, j: Integer; ps: PStr; pb1: PB; sum: Double; pr: PRow; ar: array[1..3] of PMat; tot: Integer; pp: PPNode;
procedure Ins(var r: PNode; k: Integer; const s: string); begin if r = nil then begin New(r); with r^ do begin Key := k; Data := s; L := nil; R := nil; end; end else if k < r^.Key then Ins(r^.L, k, s) else Ins(r^.R, k, s); end;
procedure InsIt(r: PPNode; k: Integer); begin while r^ <> nil do if k < r^^.Key then r := @r^^.L else r := @r^^.R; New(r^); FillChar(r^^, SizeOf(TNode), 0); r^^.Key := k; end;
procedure Walk(n: PNode; d: Integer; p: TProc); begin if n = nil then Exit; Walk(n^.L, d + 1, p); p(n, d); Walk(n^.R, d + 1, p); end;
procedure Show(n: PNode; d: Integer); begin Write(n^.Key, ':', d, n^.Data, ' '); Inc(tot, n^.Key); end;
procedure Rot(var n: PNode); var t: PNode; begin t := n^.R; n^.R := t^.L; t^.L := n; n := t; end;
procedure Kill(var n: PNode); begin if n <> nil then begin Kill(n^.L); Kill(n^.R); Dispose(n); n := nil; end; end;
procedure Append(var q: TList; k: Integer); var n: PNode; begin New(n); n^.Key := k; n^.R := nil; n^.Data := ''; q.Tail^ := n; q.Tail := @n^.R; end;
begin root := nil; Ins(root, 5, 'five'); Ins(root, 2, 'two'); Ins(root, 8, 'eight'); InsIt(@root, 6); InsIt(@root, 9); Walk(root, 0, @Show); WriteLn(tot); Rot(root); Walk(root, 0, @Show); WriteLn(root^.L^.R^.Key); Kill(root); WriteLn(root = nil);
l.Head := nil; l.Tail := @l.Head; for i := 1 to 5 do Append(l, i * i); pp := @l.Head; while pp^ <> nil do if Odd(pp^^.Key) then pp^ := pp^^.R else pp := @pp^^.R; root := l.Head; while root <> nil do begin Write(root^.Key, ' '); root := root^.R; end; WriteLn;
New(m); for i := 0 to 3 do for j := 0 to 3 do m^[i, j] := i * 4 + j; pr := @m^[2]; WriteLn(pr^[1]:0:1, m^[3][2]:0:1); ar[2] := m; ar[2]^[1, 1] := 0.5; sum := 0; for i := 0 to 3 do sum := sum + ar[2]^[i][i]; WriteLn(sum:0:2); New(ps); ps^ := 'str'; ps^[1] := 'S'; ps^ := ps^ + '!'; WriteLn(ps^, Length(ps^)); Dispose(ps); GetMem(pb1, 16); for i := 0 to 15 do pb1^[i] := i xor 5; WriteLn(pb1^[3], PInteger(@pb1^[4])^, PWord(pb1)^); FreeMem(pb1); Dispose(m); end.
