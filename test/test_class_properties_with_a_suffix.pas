{ TA.U.Nm, TA.R.X, TA.S[2], and the same bare inside class methods. }
{$mode objfpc}{$H+}
type
  TR = record X, Y: Integer; end; TI3 = array[0..2] of Integer; PR = ^TR;
  TA = class
  strict private class var FG: TA; FR: TR; FA: TI3;
  public
    N: Integer;
    class function GU: TA; static; class function GR: TR; static; class function GS: string; static; class function GA: TI3; static; class function GP: PR; static; class function GI(i: Integer): TA; static;
    class property U: TA read GU; class property R: TR read GR; class property S: string read GS; class property A: TI3 read GA; class property P: PR read GP; class property I[k: Integer]: TA read GI;
    function Nm: string; function Me: TA; class procedure Show; static; class procedure Show2; procedure Show3;
  end;
class function TA.GU: TA; begin if FG = nil then begin FG := TA.Create; FG.N := 6; end; Result := FG; end; class function TA.GR: TR; begin Result.X := 3; Result.Y := 4; end; class function TA.GS: string; begin Result := 'hey'; end; class function TA.GA: TI3; begin FA[1] := 9; Result := FA; end; class function TA.GP: PR; begin FR.Y := 11; Result := @FR; end; class function TA.GI(i: Integer): TA; begin Result := GU; Result.N := i; end;
function TA.Nm: string; begin Str(N, Result); Result := 'n' + Result; end; function TA.Me: TA; begin Result := Self; end;
class procedure TA.Show; begin WriteLn(U.Nm, U.Me.N, R.X, S[2], A[1], P^.Y, I[5].N, GU.Me.Nm); U.N := 7; U.Me.N := U.N + 1; P^.X := 2; WriteLn(U.N, P^.X); U.Me; end;
class procedure TA.Show2; begin WriteLn(U.Nm, U.Me.N, R.Y, S[1], A[0], P^.Y, I[6].N, GU.Me.Nm); U.N := 17; U.Me; WriteLn(U.N); end;
procedure TA.Show3; begin WriteLn(U.Nm, U.Me.N, R.Y, S[1], A[0], P^.Y, I[6].N, GU.Me.Nm); U.N := 27; U.Me; WriteLn(U.N); end;
begin
  TA.Show; TA.Show2; TA.U.Show3; WriteLn(TA.U.Nm, TA.U.Me.N, TA.R.X, TA.S[2], TA.A[1], TA.P^.Y, TA.I[5].N); TA.U.N := 1; TA.P^.X := 5; TA.U.Me.N := TA.U.N + TA.P^.X; WriteLn(TA.U.N, Length(TA.S), TA.S + '!'); TA.U.Free;
end.
