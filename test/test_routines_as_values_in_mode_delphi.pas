{ without @ }
{$mode delphi}
uses SysUtils, Classes;
type TFn = function: Integer; TPr = procedure(x: Integer); TEv = procedure(s: string) of object; TCmp = function(const a, b: string): Integer;
  TA = class FE: TEv; FC: Integer; procedure Fire(s: string); procedure Got(s: string); overload; procedure Got(i: Integer); overload; function Next: Integer; property E: TEv read FE write FE; class function Cmp(const a, b: string): Integer; static; end;
var cnt: Integer = 0; tr: TPr;
function Inc1: Integer; begin Inc(cnt); Result := cnt; end;
procedure Show(x: Integer); begin WriteLn('show ', x); end;
procedure TA.Fire(s: string); begin if Assigned(E) then E(s); end; procedure TA.Got(s: string); begin WriteLn('got ', s); end; procedure TA.Got(i: Integer); begin WriteLn('int ', i); end;
function TA.Next: Integer; begin Inc(FC); Result := FC; end; class function TA.Cmp(const a, b: string): Integer; begin Result := CompareText(a, b); end;
function Use(f: TFn): Integer; begin Result := f + f; end;
procedure Each(n: Integer; p: TPr); var i: Integer; begin for i := 1 to n do p(i); end;
function Order(const a: array of string; c: TCmp): string; var i: Integer; begin Result := a[0]; for i := 1 to High(a) do if c(a[i], Result) < 0 then Result := a[i]; end;
var f: TFn; a: TA; x: Integer; q: TPr;
begin
  f := Inc1; x := f; WriteLn(x, ' ', f, ' ', f() + 1); WriteLn(Use(Inc1), ' ', Use(f)); Each(2, Show); q := Show; Each(1, q); tr := q; if @tr = @q then WriteLn('vars'); if @tr <> nil then tr(9);
  a := TA.Create; a.E := a.Got; a.Fire('one'); a.FE := a.Got; a.Fire('two'); WriteLn(a.Next + a.Next); WriteLn(Order(['b', 'A', 'c'], TA.Cmp), Order(['b', 'a'], CompareStr)); a.E := nil; a.Fire('no'); a.Free;
end.
