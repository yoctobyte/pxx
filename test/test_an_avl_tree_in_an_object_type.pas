{ Everyday program. }
{$mode delphi}{$H+}{$POINTERMATH ON}
uses SysUtils, Math;
type
  PNodeRec = ^TNodeRec; TNodeRec = record Key: Integer; Val: string; Left, Right, Parent: PNodeRec; Bal: ShortInt; end;
  TTreeWalk = procedure(n: PNodeRec; depth: Integer; data: Pointer);
  TAvl = object private Root: PNodeRec; FCount: Integer; function RotL(n: PNodeRec): PNodeRec; function RotR(n: PNodeRec): PNodeRec; function H(n: PNodeRec): Integer; function Fix(n: PNodeRec): PNodeRec; function Ins(n: PNodeRec; k: Integer; const v: string): PNodeRec; procedure Kill(n: PNodeRec);
    public constructor Init; destructor Done; procedure Put(k: Integer; const v: string); function Find(k: Integer; out v: string): Boolean; procedure Walk(p: TTreeWalk; data: Pointer); property Count: Integer read FCount; end;
constructor TAvl.Init; begin Root := nil; FCount := 0; end; destructor TAvl.Done; begin Kill(Root); Root := nil; end;
procedure TAvl.Kill(n: PNodeRec); begin if n = nil then Exit; Kill(n.Left); Kill(n^.Right); Dispose(n); Dec(FCount); end;
function TAvl.H(n: PNodeRec): Integer; begin if n = nil then Result := 0 else Result := 1 + Max(H(n.Left), H(n.Right)); end;
function TAvl.RotL(n: PNodeRec): PNodeRec; begin Result := n.Right; n.Right := Result.Left; Result.Left := n; end;
function TAvl.RotR(n: PNodeRec): PNodeRec; begin Result := n.Left; n.Left := Result.Right; Result.Right := n; end;
function TAvl.Fix(n: PNodeRec): PNodeRec; var b: Integer; begin b := H(n.Left) - H(n.Right); if b > 1 then begin if H(n.Left.Left) < H(n.Left.Right) then n.Left := RotL(n.Left); Result := RotR(n); end else if b < -1 then begin if H(n.Right.Right) < H(n.Right.Left) then n.Right := RotR(n.Right); Result := RotL(n); end else Result := n; end;
function TAvl.Ins(n: PNodeRec; k: Integer; const v: string): PNodeRec; begin if n = nil then begin New(Result); Result^ := Default(TNodeRec); Result.Key := k; Result.Val := v; Inc(FCount); Exit; end; if k < n.Key then n.Left := Ins(n.Left, k, v) else if k > n.Key then n.Right := Ins(n.Right, k, v) else n.Val := v; Result := Fix(n); end;
procedure TAvl.Put(k: Integer; const v: string); begin Root := Ins(Root, k, v); end;
function TAvl.Find(k: Integer; out v: string): Boolean; var n: PNodeRec; begin n := Root; while (n <> nil) and (n.Key <> k) do if k < n.Key then n := n.Left else n := n.Right; Result := n <> nil; if Result then v := n.Val else v := '?'; end;
procedure TAvl.Walk(p: TTreeWalk; data: Pointer); procedure W(n: PNodeRec; d: Integer); begin if n = nil then Exit; W(n.Left, d + 1); p(n, d, data); W(n.Right, d + 1); end; begin W(Root, 0); end;
procedure Show(n: PNodeRec; depth: Integer; data: Pointer); begin Write(n.Key, n.Val, '/', depth, ' '); Inc(PInteger(data)^, depth); end;
var t: TAvl; i, s: Integer; v: string; p: PInteger; a: array[0..4] of Integer; q: PByte;
begin
  t.Init; for i := 1 to 10 do t.Put(i, Chr(96 + i)); t.Put(5, 'E'); s := 0; t.Walk(Show, @s); WriteLn(s, ' ', t.Count, ' ', t.Find(5, v), v, t.Find(50, v), v); t.Done; WriteLn(t.Count);
  for i := 0 to 4 do a[i] := i * 3; p := @a; WriteLn(p[2], ' ', (p + 3)^, ' ', (@a[4] - p), ' ', PInteger(p + 1)[1]); Inc(p, 2); Dec(p); WriteLn(p^, ' ', p[-1]); q := PByte(@a[1]); WriteLn(q[0], q[1]);
end.
