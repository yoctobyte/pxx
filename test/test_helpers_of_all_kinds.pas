{ record, class, type helpers together }
{$mode objfpc}{$H+}{$modeswitch typehelpers}{$modeswitch advancedrecords}
{ helpers: record, class, type helpers; inheritance; on literals, properties }
uses SysUtils;
type
  TIntH = type helper for Integer function Dbl: Integer; function Str: string; procedure Bump(n: Integer = 1); class function Zero: Integer; static; property Half: Integer read Dbl; end;
  TStrH = type helper for string function Rev: string; function Word(n: Integer): string; function GetLen: SizeInt; property Len: SizeInt read GetLen; end;
  TP = record X, Y: Integer; end; TPH = record helper for TP procedure Move(dx, dy: Integer); function S: string; constructor Create(a: Integer); end;
  TA = class N: Integer; function Nm: string; end; TAH = class helper for TA function Nm2: string; function Nm: string; end; TB = class(TA) end; TBH = class helper(TAH) for TB function Nm3: string; end;
  TE = (ea, eb, ec); TEH = type helper for TE function Nx: TE; function T: string; end; TDH = type helper for Double function Sq: Double; end;
function TIntH.Dbl: Integer; begin Result := Self * 2; end; function TIntH.Str: string; begin System.Str(Self, Result); end; procedure TIntH.Bump(n: Integer); begin Inc(Self, n); end; class function TIntH.Zero: Integer; begin Result := 0; end;
function TStrH.Rev: string; var c: Char; begin Result := ''; for c in Self do Result := c + Result; end; function TStrH.GetLen: SizeInt; begin Result := Length(Self); end; function TStrH.Word(n: Integer): string; var i: Integer; begin Result := ''; for i := 1 to Length(Self) do if Self[i] = ' ' then Dec(n) else if n = 0 then Result := Result + Self[i]; end;
procedure TPH.Move(dx, dy: Integer); begin Inc(X, dx); Self.Y := Self.Y + dy; end; function TPH.S: string; begin Result := X.Str + ':' + Y.Str; end; constructor TPH.Create(a: Integer); begin X := a; Y := a; end;
function TA.Nm: string; begin Result := 'A' + N.Str; end; function TAH.Nm2: string; begin Result := Nm + '+'; end; function TAH.Nm: string; begin Result := 'h' + inherited Nm; end; function TBH.Nm3: string; begin Result := Nm2 + Nm + '3'; end;
function TEH.Nx: TE; begin if Self = High(TE) then Result := Low(TE) else Result := Succ(Self); end; function TEH.T: string; begin WriteStr(Result, Self); end; function TDH.Sq: Double; begin Result := Self * Self; end;
var i: Integer; s: string; p: TP; a: TA; b: TB; e: TE; d: Double; ar: array[0..1] of Integer; pp: ^TP;
begin
  i := 5; WriteLn(i.Dbl, i.Str, i.Half.Dbl, Integer.Zero); i.Bump; i.Bump(3); WriteLn(i, i.Dbl, 'q'); s := 'one two three'; WriteLn(s.Rev, s.Word(1), s.Len, 'ab'.Rev, s.Word(2).Rev.Len); ar[1] := 4; ar[1].Bump; WriteLn(ar[1].Str);
  p := TP.Create(3); p.Move(1, -1); WriteLn(p.S); pp := @p; pp^.Move(1, 1); pp^.X.Bump; WriteLn(pp^.S); with p do begin Move(1, 1); X.Bump; end; WriteLn(p.S);
  a := TA.Create; a.N := 7; a.N.Bump; b := TB.Create; WriteLn(a.Nm, a.Nm2, ' ', b.Nm3, ' ', b.Nm); e := eb; WriteLn(e.Nx.T, e.Nx.Nx.T, ea.T); d := 1.5; WriteLn(d.Sq: 0: 2, d.Sq.Sq: 0: 4); a.Free; b.Free;
end.
