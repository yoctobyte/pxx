unit anonunit;
{$mode objfpc}{$H+}
interface
type
  TAct = reference to procedure;
  generic TMap<T> = reference to function(const x: T): T;
  generic TBag<T> = class
  private FI: array of T; type TM = specialize TMap<T>;
  public procedure Add(const x: T); function Mapped(k: Integer): TM; function Apply(m: TM): string; end;
function Later(const s: string): TAct;
var Log: string; AtInit: TAct;
implementation
uses SysUtils;
procedure TBag.Add(const x: T); begin SetLength(FI, Length(FI) + 1); FI[High(FI)] := x; end;
function TBag.Mapped(k: Integer): TM; var n: Integer; begin n := k; Result := function(const x: T): T begin Inc(n); Result := FI[n mod Length(FI)]; end; end;
function TBag.Apply(m: TM): string; var v: T; begin Result := ''; for v in FI do begin WriteStr(Result, Result, m.Invoke(v), ','); end; end;
function Later(const s: string): TAct; var c: Integer = 0; begin Result := procedure begin Inc(c); Log := Log + s + IntToStr(c); end; end;
var cnt: Integer;
initialization
  cnt := 5; AtInit := procedure var i: Integer; begin for i := 1 to cnt do Log := Log + '.'; end;
end.
