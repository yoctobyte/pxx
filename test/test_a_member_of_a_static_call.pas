{ Mk(1).Cl.N inside static, class and instance methods. }
{$mode objfpc}
type
  TA = class
    N: Integer; F: array[0..2] of Integer;
    class function Mk(i: Integer): TA; static;
    class function Mc(i: Integer): TA;
    class function Mz: TA; static;
    function Mi(i: Integer): TA;
    function Cl: TA; virtual;
    class function T1: TA; static;
    class function T2: TA;
    function T3: TA;
  end;
class function TA.Mk(i: Integer): TA; begin Result := TA.Create; Result.N := i; Result.F[1] := i * 2; end;
class function TA.Mc(i: Integer): TA; begin Result := Mk(i + 1); end;
class function TA.Mz: TA; begin Result := Mk(7); end;
function TA.Mi(i: Integer): TA; begin Result := Mk(N + i); end;
function TA.Cl: TA; begin Result := Mk(N + 100); end;
class function TA.T1: TA; begin Result := Mk(1).Cl; WriteLn(Mk(2).N, ' ', Mk(3).F[1], ' ', Mz.N, ' ', Mz.Cl.N, ' ', Mz().Cl.N); Mk(4).Cl; Mz.Cl; Mk(5).N := 3; end;
class function TA.T2: TA; begin Result := Mc(1).Cl; WriteLn(Mc(2).N, ' ', Mc(3).F[1], ' ', Mk(9).Cl.Cl.N); Mc(4).Cl; end;
function TA.T3: TA; begin Result := Mi(1).Cl; WriteLn(Mi(2).N, ' ', Mi(3).F[1], ' ', Mk(9).Cl.N, ' ', Mc(9).Cl.N, ' ', Mz.F[1]); Mi(4).Cl; Mk(4).Cl; end;
begin WriteLn(TA.T1.N, ' ', TA.T2.N, ' ', TA.Mk(20).T3.N); end.
