program ge;
{ A qualified nested type as a generic argument, its owner declared after the
  template: in a var section, a type section, a field, a parameter, an
  expression; a record owner, a second template, an inherited nested type. }
{$mode delphi}
type
  TElem = Byte;
  TBox<T> = class
    V: T;
    function Size: Integer;
  end;
  TPair<A, B> = record K: A; W: B; end;
  TFwd = class;
  TDerived = class
  public type
    TElem = Int64;
    PT = ^Integer;
    TIn = record X, Y: Word; end;
  public
    F: TFwd;
    class function Make: Integer; static;
  end;
  TRec = record
  type TIn = Word;
  var A: Integer;
  end;
  TFwd = class(TDerived)
  end;
  TAlias = TDerived;
  TX = TBox<TDerived.TElem>;
  THold = class
    B: TBox<TDerived.TIn>;
    P: TPair<TDerived.PT, TRec.TIn>;
    procedure Take(const q: TPair<TDerived.TElem, TRec.TIn>);
  end;
function TBox<T>.Size: Integer; begin Result := SizeOf(T); end;
class function TDerived.Make: Integer; begin Result := 11; end;
procedure THold.Take(const q: TPair<TDerived.TElem, TRec.TIn>); begin WriteLn(q.K, ' ', q.W); end;
var
  a: TBox<TDerived.TElem>;
  x: TX;
  h: THold;
  i: Integer;
  q: TPair<TDerived.TElem, TRec.TIn>;
  g: TBox<TAlias.TElem>;
  n: TBox<TFwd.PT>;
begin
  a := TBox<TDerived.TElem>.Create; a.V := 300; WriteLn(a.V, ' ', a.Size);
  x := a; WriteLn(x.V);
  h := THold.Create; h.B := TBox<TDerived.TIn>.Create; h.B.V.Y := 65535; WriteLn(h.B.V.Y, ' ', h.B.Size);
  i := 7; h.P.K := @i; h.P.W := 60000; WriteLn(h.P.K^, ' ', h.P.W);
  q.K := 1 shl 40; q.W := 5; h.Take(q);
  g := TBox<TAlias.TElem>.Create; g.V := 1 shl 33; WriteLn(g.V);
  n := TBox<TFwd.PT>.Create; n.V := @i; WriteLn(n.V^, ' ', TDerived.Make);
end.
