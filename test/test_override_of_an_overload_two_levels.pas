{$mode objfpc}{$H+}
type TB = class procedure M(x: LongInt); virtual; overload; procedure M(const s: string); virtual; overload; end;
 TD = class(TB) procedure M(x: LongInt); override; end;
 TE = class(TD) procedure M(const s: string); override; end;
procedure TB.M(x: LongInt); begin WriteLn('TB.M ', x); end; procedure TB.M(const s: string); begin WriteLn('TB.Ms ', s); end;
procedure TD.M(x: LongInt); begin inherited M(x); WriteLn('TD.M'); end;
procedure TE.M(const s: string); begin WriteLn('TE.Ms ', s); inherited M(s); end;
var b: TB; e: TE;
begin b := TE.Create; b.M('t'); b.M(4); e := TE.Create; e.M('u'); e.M(5); end.
