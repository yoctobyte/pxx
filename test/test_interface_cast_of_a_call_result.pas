{$mode objfpc}{$H+}
type IBase = IInterface; IFoo = interface ['{11111111-2222-3333-4444-555555555556}'] function Id: Integer; end;
TFoo = class(TInterfacedObject, IFoo) k: Integer; function Id: Integer; destructor Destroy; override; end;
TL = class f: array of IInterface; function Get(i: Integer): IInterface; function First: IInterface; property It[i: Integer]: IInterface read Get; default; end;
function TFoo.Id: Integer; begin Result := k; end;
destructor TFoo.Destroy; begin Write('f', k, ' '); inherited; end;
function TL.Get(i: Integer): IInterface; begin Result := f[i]; end;
function TL.First: IInterface; begin Result := Get(0); end;
procedure Go; var l: TL; x: IInterface; t: TFoo; begin l := TL.Create; SetLength(l.f, 1); t := TFoo.Create; t.k := 4; l.f[0] := t; WriteLn('a'); x := l[0]; WriteLn((x as IFoo).Id); x := l.First; WriteLn((x as IFoo).Id); WriteLn((l.Get(0) as IFoo).Id); WriteLn((l.First as IFoo).Id); x := nil; WriteLn('b'); l.f[0] := nil; WriteLn('c'); l.Free; end;
begin Go; end.
