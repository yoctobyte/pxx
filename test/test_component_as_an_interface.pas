{ TComponent with IHi; dynlibs }
{$mode objfpc}{$H+}
uses SysUtils, Classes, dynlibs;
type IHi = interface['{D91C9AF4-3C93-420F-A303-BF5BA82BFD23}'] function Hi(x: Integer): Integer; end;
 TC = class(TComponent, IHi) function Hi(x: Integer): Integer; destructor Destroy; override; end;
function TC.Hi(x: Integer): Integer; begin Result := x * 2 + ComponentCount; end;
destructor TC.Destroy; begin WriteLn('gone ', Name); inherited; end;
var c: TC; h: IHi; o: TComponent; L: TLibHandle = NilHandle; u: IUnknown;
begin o := TComponent.Create(nil); c := TC.Create(o); c.Name := 'cc'; h := c; WriteLn(h.Hi(4)); u := h; h := nil; u := nil; WriteLn(c.Name, L = NilHandle); o.Free; WriteLn('end'); end.
