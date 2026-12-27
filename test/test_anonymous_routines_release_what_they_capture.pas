{ managed values of every kind, no leak; fpc 3.2.2 has none of it }
{$mode delphi}
uses SysUtils;
type TAct = reference to procedure; TMk = reference to function(k: Integer): TAct; TRec = record a: string; b: array[0..1] of Integer; end; TArr = array of string;
var live: Integer;
type TObs = class(TInterfacedObject) constructor Create; destructor Destroy; override; end;
constructor TObs.Create; begin Inc(live); end; destructor TObs.Destroy; begin Dec(live); inherited; end;
function Work(const s: string; r: TRec; const o: array of Integer; k: Integer = 3): Integer;
var ar: TArr; ob: IInterface; a: TAct; m: TMk; q: TRec; sum: Integer = 7; ch: Char;
begin
  ob := TObs.Create; SetLength(ar, 2); ar[0] := s; q := r; q.b[1] := 5; ch := 'z';
  a := procedure begin ar[1] := ar[0] + r.a + IntToStr(o[1] + High(o)) + ch; Inc(q.b[1], k); sum := sum + q.b[1]; if ob <> nil then with q do b[0] := b[0] + 1; end;
  a; a; m := function(k: Integer): TAct var z: string; begin z := StringOfChar('q', k); Result := procedure begin ar[1] := ar[1] + z; end; end;
  m(2)(); a := m(1); a(); Result := sum; if live <> 1 then WriteLn('live ', live);
  if k = 3 then WriteLn(ar[1], ' ', q.a, ' ', q.b[1], ' ', Result);
end;
var r: TRec; i: Integer; u: PtrUInt; t: Integer;
begin r.a := '-r-'; r.b[0] := 1; t := 0; t := Work('s', r, [4, 5]); for i := 1 to 50 do t := t + Work('s' + IntToStr(i), r, [i, i], 4); u := GetHeapStatus.TotalAllocated;
 for i := 1 to 5000 do t := t + Work('s' + IntToStr(i), r, [i, i], 4); WriteLn(t, ' ', live, ' ', GetHeapStatus.TotalAllocated - u < 2000); end.
