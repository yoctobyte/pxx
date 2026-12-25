{ Take(TFoo.Create) makes an object in mode delphi. }
{$mode delphi}
type TL<T> = class constructor Create; end; TLI = TL<Integer>;
  TP = class procedure A2(const b: TLI); procedure A3(b: TLI); end;
constructor TL<T>.Create; begin end;
procedure TP.A2(const b: TLI); begin WriteLn(b <> nil); end;
procedure TP.A3(b: TLI); begin WriteLn(b <> nil); end;
var p: TP;
begin p := TP.Create; p.A2(TLI.Create); p.A3(TLI.Create()); p.A2(TL<Integer>.Create); end.
