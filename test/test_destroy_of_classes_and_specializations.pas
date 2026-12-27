{ plain, inherited and generic }
{$mode objfpc}{$H+}
type TV = class end; TW = class(TV) A: string; end; generic TG<T> = class F: T; end; TGI = specialize TG<Integer>;
 TX = class V: TV; W: TW; G: TGI; destructor Destroy; override; end;
destructor TX.Destroy; begin V.Destroy; G.Destroy; WriteLn('d'); inherited; end;
var v: TV; w: TW; x: TX; o: TObject;
begin v := TV.Create; v.Destroy; w := TW.Create; w.Destroy; x := TX.Create; x.V := TV.Create; x.G := TGI.Create; x.W := nil; o := TV.Create; o.Destroy; with x do begin V.Destroy; G.Destroy; end; WriteLn('ok'); end.
