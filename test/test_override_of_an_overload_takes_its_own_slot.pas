{$mode objfpc}{$H+}
type TB = class procedure M(x: LongInt); virtual; overload; procedure M(const s: string); virtual; overload; procedure M(o: TObject); virtual; overload; procedure M(a, b: LongInt); virtual; overload; end;
 TE = class(TB) procedure M(const s: string); override; end;
 TF = class(TE) procedure M(a, b: LongInt); override; procedure M(o: TObject); override; end;
procedure TB.M(x: LongInt); begin WriteLn('TB.M ', x); end; procedure TB.M(const s: string); begin WriteLn('TB.Ms ', s); end;
procedure TB.M(o: TObject); begin WriteLn('TB.Mo ', o = nil); end; procedure TB.M(a, b: LongInt); begin WriteLn('TB.M2 ', a, b); end;
procedure TE.M(const s: string); begin WriteLn('TE.Ms ', s); inherited M(s); end;
procedure TF.M(a, b: LongInt); begin WriteLn('TF.M2 ', a, b); end; procedure TF.M(o: TObject); begin WriteLn('TF.Mo ', o.ClassName); end;
var b: TB;
begin b := TE.Create; b.M('t'); b.M(4); b.M(b); b.M(1, 2); b := TF.Create; b.M('t'); b.M(4); b.M(b); b.M(1, 2); end.
