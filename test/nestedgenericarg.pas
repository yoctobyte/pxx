{$mode delphi}
unit nestedgenericarg;
interface
uses Generics.Collections;
type
  TNRec<T> = record V: T; N: Integer; end;
  TC = class
  private type
    TNRec_S = TNRec<string>;
    TNRec_O = TNRec<TObject>;
  private
    LS: TList<TNRec_S>;
    LO: TList<TNRec_O>;
  public procedure Go; end;
implementation
procedure TC.Go; var r: TNRec_S; o: TNRec_O; begin LS := TList<TNRec_S>.Create; LO := TList<TNRec_O>.Create; r.V := 'x'; r.N := 3; LS.Add(r); r.V := 'y'; LS.Add(r); o.V := Self; o.N := 1; LO.Add(o); WriteLn(LS[0].V, LS[1].V, LS.Count, LO[0].V = Self); LS.Free; LO.Free; end;
end.
