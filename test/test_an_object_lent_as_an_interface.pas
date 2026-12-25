{ An object given to a const interface parameter is not counted. }
{$mode objfpc}{$H+}
type I1 = interface ['{11111111-2222-3333-4444-555555555555}'] function V: Integer; end; TIm = class(TInterfacedObject, I1) F: Integer; constructor Create(a: Integer); function V: Integer; destructor Destroy; override; end;
 TP = procedure(const x: I1); TM = procedure(const x: I1) of object; TB = class procedure A(const x: I1); virtual; procedure B(const x: I1); end; TD = class(TB) procedure A(const x: I1); override; end;
constructor TIm.Create(a: Integer); begin F := a; end; function TIm.V: Integer; begin Result := F; end; destructor TIm.Destroy; begin WriteLn('free ', F); inherited; end;
procedure C(const x: I1); begin WriteLn('c', x.V); end;
procedure TB.A(const x: I1); begin WriteLn('A', x.V); end; procedure TB.B(const x: I1); begin WriteLn('B', x.V); end; procedure TD.A(const x: I1); begin inherited A(x); WriteLn('D', x.V); end;
procedure Arr(const x: array of I1); begin WriteLn('n', Length(x), x[0].V); end;
var p: TP; m: TM; b: TB; o: TIm;
begin p := @C; b := TD.Create; m := @b.B; o := TIm.Create(1); p(o); WriteLn(o.RefCount); m(o); WriteLn(o.RefCount); b.A(o); b.B(o); WriteLn(o.RefCount); o.Free; WriteLn('end'); end.
