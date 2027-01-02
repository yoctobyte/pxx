program test_members_private_to_another_unit;
{$mode delphi}
uses names_hidden_members_unit;
type
  TUC = class(TUB) procedure Q; end;
  TG<T> = class Val: T; function Kind: string; property Cur: T read Val write Val; end;
  TGS<T> = class(TG<T>) Kind: T; Cur: string; procedure Z(x: T); end;
  TE = class constructor Create(n: Integer); overload; constructor Create; overload; function Free2: Integer; destructor Destroy; override; end;
  TF = class(TE) Free2: string; ClassKind: Integer; end;
  IA = interface function Name: string; end;
  IB = interface(IA) function Name(n: Integer): string; overload; end;
constructor TE.Create(n: Integer); begin Create; writeln('n', n); end;
constructor TE.Create; begin inherited Create; writeln('c'); end;
function TE.Free2: Integer; begin Result := 2; end;
destructor TE.Destroy; begin writeln('d'); inherited; end;
function TG<T>.Kind: string; begin Result := 'kind'; end;
procedure TGS<T>.Z(x: T); begin Kind := x; Cur := 'cur'; Val := x; writeln(Kind, Cur, Val, ' ', inherited Kind, ' ', inherited Cur); end;
procedure TUC.Q; begin F := F + 1; writeln(M, ' ', P, ' ', F); end;
var c: TUC; g: TGS<Integer>; f: TF; h: TG<Integer>;
begin
  c := TUC.Create; c.SetAll; c.Q; writeln(c.M, ' ', c.P, ' ', c.F, ' ', c.Show); with c do writeln(M, ' ', P, ' ', F);
  g := TGS<Integer>.Create; g.Z(5); h := g; h.Cur := 8; writeln(g.Kind, g.Cur, g.Val, h.Kind, h.Cur);
  f := TF.Create(4); f.Free2 := 'ff'; writeln(f.Free2, TE(f).Free2); f.Free; g.Free; c.Free;
end.
