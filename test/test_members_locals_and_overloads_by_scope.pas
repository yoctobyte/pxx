program test_members_locals_and_overloads_by_scope;
{$mode delphi}
uses names_scope_levels_unit;
type
  IFoo = interface ['{11111111-2222-3333-4444-555555555555}'] function Val: Integer; end;
  TFoo = class(TInterfacedObject, IFoo) private FV: Integer; type TIn = (iA, iB); const C = iB; var M: TIn; public function Val: Integer; function IFoo.Val = IVal; function IVal: Integer; constructor Create(V: Integer); property Value: Integer read FV write FV; end;
  TBar = class(TFoo) Value: string; function Val: string; reintroduce; procedure P; end;
  TS = set of (sA, sB, sC);
constructor TFoo.Create(V: Integer); begin FV := V; M := C; end;
function TFoo.Val: Integer; begin Result := FV; end;
function TFoo.IVal: Integer; begin Result := -FV; end;
function TBar.Val: string; begin Result := 'bar'; end;
procedure TBar.P; var s: TS; kB: Integer; begin Value := 'x'; inherited Value := 9; writeln(Value, ' ', inherited Value, ' ', Val, ' ', inherited Val, ' ', Ord(M)); s := [sB]; kB := 4; writeln(sB in s, ' ', kB, ' ', Ord(names_scope_levels_unit.kB)); end;
function Over(x: Integer): string; overload; begin Result := 'int'; end;
function Over(const x: string): string; overload; begin Result := 'str'; end;
function Over(x: Double): string; overload; begin Result := 'dbl'; end;
procedure Loc; function Over(x: Integer): string; begin Result := 'loc'; end; begin writeln(Over(1)); end;
procedure Par(Size: Integer; var Level: Integer; const Mask: string); var wtb: Integer; begin wtb := Size; Level := wtb + names_scope_levels_unit.Level; writeln(Size, Level, Mask, names_scope_levels_unit.Size, names_scope_levels_unit.Mask); end;
function Fact(n: Integer): Integer; begin if n < 2 then Fact := 1 else Fact := n * Fact(n - 1); end;
function NoArg: Integer; begin NoArg := 5; Result := Result + 1; end;
function Res: Integer; var x: Integer; begin Result := 3; x := Result; Res := x + Result; if Result = 6 then Exit(Result * 2); end;
var f: IFoo; b: TBar; l: Integer;
begin
  f := TFoo.Create(6); writeln(f.Val); b := TBar.Create(3); b.P; writeln(b.Val, TFoo(b).Val, TFoo(b).Value, b.Value);
  writeln(Over(1), Over('a'), Over('ab'), Over(1.5)); Loc; l := 2; Par(l, l, 'q'); writeln(l, ' ', Level, ' ', Fact(5), ' ', NoArg, ' ', Res); b.Free;
end.
