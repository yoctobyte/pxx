program test_variant_arithmetic_with_booleans_and_fractions; {$mode objfpc}{$H+}
uses sysutils, variants;
procedure p(const s: string; const r: Variant); begin write(s, '=', vartostr(r), ' '); end;
procedure v(const a, b: Variant);
begin write('[', vartostr(a), ',', vartostr(b), '] '); try p('+', a + b); except write('+E '); end; try p('-', a - b); except write('-E '); end; try p('*', a * b); except write('*E '); end;
 try p('div', a div b); except write('divE '); end; try p('mod', a mod b); except write('modE '); end; try p('shl', a shl 1); except write('shlE '); end; writeln; end;
procedure b(const a, b: Variant); begin write('[', vartostr(a), ',', vartostr(b), '] '); try p('and', a and b); except write('andE '); end; try p('or', a or b); except write('orE '); end; try p('xor', a xor b); except write('xorE '); end; writeln; end;
var x, y: Variant;
begin v(True, 2); v(2, True); v(True, True); v(False, 3); v('12', 5); v(12, '5'); v(7.9, 2); v(-7, 2); v(7.5, 2); v(6.5, 3); v('9', '2'); v(1, 'x10'); v(True, 1.5); v(-2.5, 2);
  b(True, 2); b(False, 3); b(True, True); b(True, False); b(False, False); b(6, 3); b(6.6, 3); b('6', 3); b(5, '12');
  x := True; y := x and x; writeln(y, ' ', y = True, ' ', y = x, ' ', vartype(y)); y := x or False; if y then writeln('yes'); y := x xor x; if not y then writeln('no'); end.
