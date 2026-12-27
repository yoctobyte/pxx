{ routine and method values, metaclasses }
{$mode objfpc}
type IA = interface function Id: Integer; function Me: IA; end; TB = class(TInterfacedObject, IA) N: Integer; constructor Create; function Id: Integer; function Me: IA; destructor Destroy; override; end;
TMkF = function(k: Integer): IA; TMkM = function(k: Integer): IA of object; TBC = class of TBase; 
TBase = class function Mk(k: Integer): IA; virtual; class function CMk(k: Integer): IA; virtual; end; TD = class(TBase) function Mk(k: Integer): IA; override; class function CMk(k: Integer): IA; override; end;
var live, made: Integer;
constructor TB.Create; begin Inc(live); Inc(made); N := made; end; destructor TB.Destroy; begin Dec(live); inherited; end; function TB.Id: Integer; begin Result := N; end; function TB.Me: IA; begin Result := Self; end;
function F(k: Integer): IA; var t: IA; begin t := TB.Create; Result := TB.Create; if k < 0 then Result := t; end;
function TBase.Mk(k: Integer): IA; begin Result := nil; end; class function TBase.CMk(k: Integer): IA; begin Result := nil; end; function TD.Mk(k: Integer): IA; begin Result := F(k); end; class function TD.CMk(k: Integer): IA; begin Result := F(k); end;
function Use(const a: IA): Integer; begin Result := a.Id; end; function UseV(a: IA): Integer; begin Result := a.Me.Id; end;
procedure Run; var a, b: IA; p: TMkF; m: TMkM; o: TBase; c: TBC; i, s: Integer; arr: array of IA;
begin p := @F; o := TD.Create; m := @o.Mk; c := TD; s := 0; SetLength(arr, 3);
 for i := 1 to 5 do begin a := p(i); b := a.Me; a := m(i); a := o.Mk(-i); a := c.CMk(i); a := b.Me.Me; arr[i mod 3] := m(i); arr[0] := arr[i mod 3].Me; s := s + a.Id + b.Id + Use(p(i)) + UseV(m(-i)) + Use(a.Me) + c.CMk(i).Me.Id + p(i).Id; p(i); m(i); o.Mk(i); a.Me; end;
 WriteLn(s, ' ', live < 25); a := a.Me; a := nil; b := nil; o.Free; end;
begin Run; WriteLn(live, ' ', made); end.
