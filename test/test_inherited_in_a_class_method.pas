{$mode objfpc}{$H+}
type TB = class procedure M(k: LongInt); virtual; class procedure Ms(const s: string); virtual; end; TE = class(TB) procedure M(k: LongInt); override; class procedure Ms(const s: string); override; end; TBC = class of TB;
procedure TB.M(k: LongInt); begin WriteLn('TB.M ', k); end;
class procedure TB.Ms(const s: string); begin WriteLn('TB.Ms ', s, ClassName); end;
procedure TE.M(k: LongInt); begin inherited M(k); inherited Ms('i'); WriteLn('TE.M'); end;
class procedure TE.Ms(const s: string); begin WriteLn('TE.Ms ', s, ClassName); inherited Ms(s); end;
var c: TBC; b: TB;
begin c := TE; c.Ms('a'); TE.Ms('b'); b := TE.Create; b.Ms('c'); b.M(2); b.Free; end.
