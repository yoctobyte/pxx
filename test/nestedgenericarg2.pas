{$mode delphi}
unit nestedgenericarg2;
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
  protected
    procedure CS(const A: array of TNRec_S);
    procedure CO(const A: array of TNRec_O);
    class function MkS(const s: string): TNRec_S; inline; static;
  public constructor Create; destructor Destroy; override; procedure Go; end;
implementation
constructor TC.Create; begin LS := TList<TNRec_S>.Create; LO := TList<TNRec_O>.Create; end;
destructor TC.Destroy; begin LS.Free; LO.Free; inherited; end;
procedure TC.CS(const A: array of TNRec_S); var r: TNRec_S; begin for r in A do begin LS.Add(r); Write(r.V, ' '); end; WriteLn(LS.Count, LS[0].V); end;
procedure TC.CO(const A: array of TNRec_O); begin LO.Add(A[0]); WriteLn(LO[0].N); end;
class function TC.MkS(const s: string): TNRec_S; begin Result.V := s; Result.N := 1; end;
procedure TC.Go; var o: TNRec_O; begin CS([MkS('a'), MkS('b')]); o.V := nil; o.N := 9; CO([o]); end;
end.
