program test_own_routines_named_like_a_builtin;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type
  TColor = (Red, Green, Blue);
  TBox = record
    Red: Integer; Len: Integer;
    function Sum(Green: Integer): Integer;
    class function Make(R, L: Integer): TBox; static;
  end;
  TA = class
    V: Integer; constructor Create(AV: Integer);
    function Get(const V2: Integer): Integer; function Get: Integer; overload;
  end;
  TB = class(TA) W: string; function Both: string; end;
function TBox.Sum(Green: Integer): Integer; begin Result := Red + Green + Len + Ord(Blue); end;
class function TBox.Make(R, L: Integer): TBox; begin Result.Red := R; Result.Len := L; end;
constructor TA.Create(AV: Integer); begin Self.V := AV; AV := 99; end;
function TA.Get(const V2: Integer): Integer; begin Result := V * V2; end;
function TA.Get: Integer; begin Get := V; end;
function TB.Both: string; begin str(V, Result); Result := W + '=' + Result; end;
function Outer(n: Integer): Integer;
  function Inner(n: Integer): Integer;
    function Deep: Integer; begin Deep := n * 100; n := n + 1; end;
  begin Inner := Deep + n; if n > 3 then Inner := Inner(n - 2) + 1; end;
var Result2: Integer;
begin Result2 := Inner(n + 1); Outer := Result2 + n; end;
var b: TBox; x: TB; c: TColor; Length: Integer; i: Integer;
  function Ord(i: Integer): Integer; begin Ord := i + 1000; end;
begin
  b := TBox.Make(4, 5); writeln(b.Sum(6)); with b do writeln(Red, ' ', Len, ' ', System.Ord(Green));
  x := TB.Create(3); x.W := 'sv'; writeln(x.Both, ' ', x.Get, ' ', x.Get(5), ' ', TA(x).V);
  writeln(Outer(1), ' ', Outer(4));
  Length := 3; writeln(Length, ' ', System.Length('abcd'), ' ', Ord(5), ' ', System.Ord('A'));
  for c := Red to Blue do write(System.Ord(c), c, ' '); writeln;
  for i := 1 to 2 do begin with b do Len := Len + i; end; writeln(b.Len);
  x.Free;
end.
