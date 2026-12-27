unit publicaliases;
{$mode objfpc}{$H+}
interface
type TA = record N: Integer; S: string; end; TB = record N: Integer; S: string; end;
procedure StepA(var a: TA; k: Integer); external name 'PA_STEP';
procedure StepB(var b: TB; k: Integer); external name 'PA_STEP';
function Twice(x: Integer): Integer;
implementation
function Again(x: Integer): Integer; external name 'PA_TWICE';
type TC = record N: Integer; S: string; end;
procedure Step(var c: TC; k: Integer); [public, alias: 'PA_STEP'];
begin c.N := c.N + Again(k); c.S := c.S + '!'; end;
function Twice(x: Integer): Integer; [public, alias: 'PA_TWICE'];
begin Result := x * 2; end;
end.
