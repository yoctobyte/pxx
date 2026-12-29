{ Length and assignment of a PWideChar without PXX_WIDE_PAYLOAD }
{$mode objfpc}{$H+}
var a: array[0..4] of WideChar; p: PWideChar; n: Integer; w: WideString; u: UnicodeString;
function F: UnicodeString; begin F := 'abc'; end;
begin
  a[0] := 'a'; a[1] := 'b'; a[2] := 'c'; a[3] := 'd'; a[4] := #0; p := @a[0];
  WriteLn(Length(p)); n := Length(p); WriteLn(n); w := p; WriteLn(Length(w)); u := w + 'x'; WriteLn(Length(u), ' ', Length(F), ' ', Length(w + 'yz'), ' ', Length(UnicodeString('abc')));
end.
