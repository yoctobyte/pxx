{ Lifetimes of objects constructed in an argument, stored by the callee. }
{$mode objfpc}{$H+}
type I1 = interface function V: Integer; end; TIm = class(TInterfacedObject, I1) F: Integer; constructor Create(a: Integer); function V: Integer; destructor Destroy; override; end;
constructor TIm.Create(a: Integer); begin F := a; end; function TIm.V: Integer; begin Result := F; end; destructor TIm.Destroy; begin WriteLn('free ', F); inherited; end;
var a: array of I1;
procedure Add1(const x: I1); begin a[0] := x; end;
procedure Add2(const x: I1); var h: I1; begin h := x; a[0] := h; end;
procedure Add3(x: I1); begin a[0] := x; end;
begin SetLength(a, 2);
 Add1(TIm.Create(1)); a[0] := nil; WriteLn('1 done'); Add2(TIm.Create(2)); a[0] := nil; WriteLn('2 done'); Add3(TIm.Create(3)); a[0] := nil; WriteLn('3 done');
 a[0] := TIm.Create(4); a[0] := Default(I1); WriteLn('4 done'); a[1] := TIm.Create(5); SetLength(a, 1); WriteLn('5 done'); a[0] := TIm.Create(6); a := nil; WriteLn('6 done'); end.
