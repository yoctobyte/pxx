{ functions, methods, nested routines }
{$mode objfpc}{$H+}
type TB = array[0..3] of SmallInt; PB = ^TB; TRow = array[0..9] of TB; PRow = ^TRow; TK = class procedure Q(const a: array of PRow); virtual; end; TF = function(const a: array of PRow): Boolean;
var d: TRow; ra: array[0..1] of PRow; k: Integer; da: array of PRow; f: TF; r: record a: array[0..1] of PRow; end;
function E(var st: Integer; const b: TB; n: Integer): Boolean; begin WriteLn(b[0], ' ', b[n]); Inc(st); E := True; end;
function M(const a: array of PRow): Boolean; var s: Integer; begin s := 0; if E(s, a[1]^[0], 2) then WriteLn(a[1]^[0][0], ' ', a[1]^[1][3], ' ', a[1]^[1, 2]); M := s = 1; end;
procedure N(var a: array of PRow); var b: PB; begin b := @a[0]^[1]; WriteLn(b^[1]); b := PB(a[0]); Inc(b); WriteLn(b^[2]); a[0]^[1][1] := 5; WriteLn(High(a[0]^[1])); end;
procedure TK.Q(const a: array of PRow); procedure Z; begin WriteLn(a[0]^[1][0]); end; begin Z; WriteLn(a[High(a)]^[0][3]); end;
begin for k := 0 to 3 do begin d[0][k] := k + 1; d[1][k] := -k - 1; end; ra[0] := @d; ra[1] := @d; M(ra); N(ra); f := @M; WriteLn(f(ra)); SetLength(da, 2); da[0] := @d; da[1] := @d; M(da); r.a := ra; M(r.a); M([@d, @d]); TK.Create.Q(ra); end.
