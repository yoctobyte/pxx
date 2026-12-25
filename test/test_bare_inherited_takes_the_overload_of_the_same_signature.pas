{ inherited; among overloads. }
{$mode objfpc}{$H+}
type
  TA = class procedure S(n: Longint); overload; virtual; procedure S(const n: Int64); overload; virtual; procedure S(const n: string); overload; virtual; function F(a: Integer): string; overload; virtual; function F(a: Double): string; overload; virtual; end;
  TB = class(TA) procedure S(const n: Int64); override; procedure S(const n: string); override; function F(a: Double): string; override; end;
  TC = class(TB) procedure S(n: Longint); override; procedure S(const n: string); override; end;
procedure TA.S(n: Longint); begin WriteLn('A long ', n); end;
procedure TA.S(const n: Int64); begin WriteLn('A int64 ', n); end;
procedure TA.S(const n: string); begin WriteLn('A str ', n); end;
function TA.F(a: Integer): string; begin Result := 'Ai'; end;
function TA.F(a: Double): string; begin Result := 'Ad'; end;
procedure TB.S(const n: Int64); begin Write('B '); inherited; end;
procedure TB.S(const n: string); begin Write('B '); inherited; end;
function TB.F(a: Double): string; begin Result := 'B' + inherited; Result := Result + inherited F(1); end;
procedure TC.S(n: Longint); begin Write('C '); inherited; end;
procedure TC.S(const n: string); begin Write('C '); inherited S(n); inherited; end;
var a: TA; b: Byte;
begin a := TC.Create; b := 3; a.S(Int64(5)); a.S(Longint(6)); a.S('x'); a.S(b); WriteLn(a.F(1), a.F(1.5)); end.
