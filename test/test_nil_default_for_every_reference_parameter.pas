{ const a: TArray<string> = nil and its siblings. }
{$mode delphi}
uses SysUtils;
type TI = array of Integer; TS = TArray<string>; TProc1 = procedure(x: Integer); TC = class; TC2 = class of TC; IA = interface end; TSt = set of Byte;
  TC = class procedure M(const a: TS = nil; b: TI = nil; c: TC = nil; d: TProc1 = nil; e: TC2 = nil; f: PChar = nil; g: IA = nil; h: Pointer = nil); procedure S(s: TSt = []; t: TS = nil); end;
procedure TC.M(const a: TS; b: TI; c: TC; d: TProc1; e: TC2; f: PChar; g: IA; h: Pointer); begin WriteLn(Length(a), Length(b), c = nil, Assigned(d), e = nil, f = nil, g = nil, h = nil); end;
procedure TC.S(s: TSt; t: TS); begin WriteLn(s = [], Length(t)); end;
procedure P(x: Integer; const a: TArray<string> = nil; b: TI = nil); begin WriteLn(x, Length(a), Length(b)); end;
var o: TC; begin o := TC.Create; o.M; o.M(TS.Create('a', 'b')); o.S; o.S([1]); P(1); P(2, TS.Create('x')); P(3, nil, TI.Create(1, 2, 3)); end.
