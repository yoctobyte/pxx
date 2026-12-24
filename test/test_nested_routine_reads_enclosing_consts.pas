program test_nested_routine_reads_enclosing_consts;
{ A nested routine reads the constants of the routine around it. }
{$mode objfpc}{$H+}
type
  TE = (ea, eb, ec);
  TC = class
    F: Integer;
    procedure M;
  end;
const G = 1000;
procedure O(n: Integer);
const
  A = 5; B = -A * 2; C = 'c'; D = 2.5; E = ec; T = A > 3; Big = 5000000000;
  N1 = SizeOf(Integer) + G; Name = 'str'; S = [1, 3];
  Ty: Integer = 7;
type TA = array[0..A] of Byte;
var v: Integer;
  procedure J; inline;
  const A = 'own';
  begin WriteLn(A, B, C); end;
  function I(k: Integer): Integer;
    procedure Deep;
    var x: TA;
    begin x[A] := 9; WriteLn(A, ' ', B, ' ', C, ' ', D:0:1, ' ', Ord(E), ' ', T, ' ', Big, ' ', x[A]); end;
  var q: array[1..A] of Integer;
  begin
    q[A] := k;
    if k > 0 then Result := I(k - 1) + A else Result := N1;
    v := v + A;
    if k = 0 then Deep;
    case k of A: WriteLn('five'); B..0: WriteLn('low'); end;
  end;
  procedure K;
  label 1;
  begin if E = ec then goto 1; WriteLn('no'); 1: WriteLn(Name, 3 in S, High(TA), Ty, n); end;
begin v := 0; J; WriteLn(I(6)); K; WriteLn(v, A); end;
procedure TC.M;
const P = 3; Q = P;
  function R: Integer;
  const P = 'x';
  begin F := F + Q; Result := F * Length(P); end;
begin F := 4; WriteLn(R, P); end;
var x: TC;
begin O(1); x := TC.Create; x.M; end.
