{ s: string = Name + 'x' in routines, methods, records, interfaces. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils;
const CC = 'mine'; C1 = '-'; E0 = ''; TS: string = 'typed';
type T = class public procedure M(const s: string = CC + C1; p: PChar = CC); constructor Create(a: string = LineEnding; b: ShortString = C1; c: Char = C1); end;
 TR = record procedure Q(s: string = 'a' + CC; n: Integer = 4); end;
 I1 = interface procedure Z(const s: string = CC); end;
 TI = class(TInterfacedObject, I1) procedure Z(const s: string = CC); end;
procedure TI.Z(const s: string); begin WriteLn('Z', s); end;
procedure T.M(const s: string; p: PChar); begin WriteLn(s, '|', p); end;
constructor T.Create(a: string; b: ShortString; c: Char); begin WriteLn(Length(a), b, c); end;
procedure TR.Q(s: string; n: Integer); begin WriteLn(s, n); end;
procedure P(const s: string = CC; const e: string = E0; w: WideString = CC; u: UnicodeString = C1 + CC); begin WriteLn(s, '[', e, ']', w, u); end;
procedure P2(const s: string = CC + C1 + 'x'#33); forward;
procedure P2(const s: string = CC + C1 + 'x'#33); begin WriteLn(s); end;
var r: TR; i: I1;
begin P; P('q'); P2; with T.Create do begin M; M('z'); Free; end; r.Q; r.Q('b'); i := TI.Create; i.Z; end.
