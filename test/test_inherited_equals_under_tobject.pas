{ inherited Equals, GetHashCode and ToString of TObject }
{$mode objfpc}{$H+}
uses SysUtils;
type TA = class V: Integer; function Equals(o: TObject): Boolean; override; function GetHashCode: PtrInt; override; function ToString: string; override; end;
TC = class function Equals(a, b: Integer): Boolean; overload; function Q(o: TObject): Boolean; end;
function TA.Equals(o: TObject): Boolean; begin if o is TA then Result := TA(o).V = V else Result := inherited Equals(o); end;
function TA.GetHashCode: PtrInt; begin Result := inherited GetHashCode; if Result = PtrInt(Pointer(Self)) then Result := V; end;
function TA.ToString: string; begin Result := '<' + inherited ToString + '>'; end;
function TC.Equals(a, b: Integer): Boolean; begin Result := a = b; end;
function TC.Q(o: TObject): Boolean; begin Result := inherited Equals(o); end;
var a, b: TA; c: TC; o: TObject; s: string;
begin a := TA.Create; b := TA.Create; c := TC.Create; o := a; b.V := 0; WriteLn(a.Equals(b), o.Equals(c), c.Q(c), c.Q(a), c.Equals(2, 2), a.GetHashCode, a.ToString); s := '\a\b/c'; DoDirSeparators(s); WriteLn(s); end.
