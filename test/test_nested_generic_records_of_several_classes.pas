{ several classes and records }
{$mode delphi}
type
  TE = record end;
  TNRec<T> = record V: T; N: Integer; end;
  TNode<A, B> = record K: A; I: B; N: Integer; end;
  TL<T> = class F: T; end;
  TC = class
  private type
    TNRec_S = TNRec<string>;
    TNRec_O = TNRec<TObject>;
    TNode_S = TNode<string, TE>;
    TNode_E = TNode<TE, TE>;
  private
    A: TL<TNode_S>; B: TL<TNode_E>; LS: TL<TNRec_S>; LO: TL<TNRec_O>;
  end;
var c: TC;
begin c := TC.Create; c.A := TL<TC.TNode_S>.Create; c.A.F.K := 'x'; WriteLn(c.A.F.K); c.A.Free; c.Free; end.
