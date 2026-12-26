{ A field after a pointer field. }
{$mode objfpc}{$H+}
type PNode = ^TNode; PV = ^Integer; TKids = array[0..1] of PNode; TDyn = array of PNode; TNode = record V: Integer; S: string; K: TKids; P: PV; D: TDyn; N: PNode; end;
var a, b: TNode;
begin a.V := 1; b.V := 2; b.S := 'bee'; a.K[1] := @b; SetLength(a.D, 2); a.D[1] := @b; a.N := @a; WriteLn(a.K[1]^.S, a.D[1]^.S, a.N^.D[1]^.V, a.N^.K[1]^.S); end.
