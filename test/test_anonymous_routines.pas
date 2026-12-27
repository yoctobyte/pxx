{ captured variables are shared; fpc 3.2.2 has none of it }
{$mode delphi}
uses SysUtils;
type TPred = reference to function(const x: Integer): Boolean; TProc0 = reference to procedure; TFn<T, R> = reference to function(a: T): R; TStrP = reference to procedure(const s: string);
function Count(const a: array of Integer; p: TPred): Integer; var v: Integer; begin Result := 0; for v in a do if p(v) then Inc(Result); end;
function Counter(start: Integer): TFn<Integer, Integer>; var n: Integer; begin n := start; Result := function(a: Integer): Integer begin Inc(n, a); Result := n; end; end;
procedure Run(p: TProc0); begin p; p(); end;
procedure Demo(lim: Integer);
var s: string; i: Integer; ps: array[0..2] of TProc0; f: TPred; lg: TStrP;
begin s := ''; WriteLn(Count([1, 5, 9, 12], function(const x: Integer): Boolean begin Result := x > lim; end));
  lg := procedure(const t: string) begin s := s + '<' + t + '>'; end; lg('a'); lg('b'); Run(procedure begin lg('r'); Inc(lim); end); WriteLn(s, ' ', lim);
  f := function(const x: Integer): Boolean var y: Integer; begin y := x * 2; Result := y > lim; end; WriteLn(f(4), f(3));
  for i := 0 to 2 do ps[i] := procedure begin Write(i, ' '); end; for i := 0 to 2 do ps[i](); WriteLn; end;
var c, d: TFn<Integer, Integer>; g: TFn<string, string>;
begin c := Counter(10); d := Counter(100); WriteLn(c(1), ' ', c(2), ' ', d(5), ' ', c(0)); Demo(7);
 g := function(a: string): string begin Result := UpperCase(a) + '!'; end; WriteLn(g('x')); g := nil; WriteLn(Assigned(g)); end.
