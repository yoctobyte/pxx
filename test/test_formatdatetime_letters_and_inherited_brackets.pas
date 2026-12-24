{$mode objfpc}{$H+}
{ FormatDateTime's letters; `[..]` in an inherited call }
uses SysUtils;
const F: array[0..29] of string = ('ddd d mmm yy', 'dddd, dd mmmm yyyy', 'c', 'f', 't', 'tt', 'ddddd', 'dddddd', 'hh:mm', 'h:m:s', 'mm/dd hh:mm:ss', 'h am/pm', 'hh:nn AMPM', 'h:nn a/p', 'yyyy-mm-dd"T"hh:nn:ss.zzz', 'z zz zzz', 'y yy yyy yyyy', 'd dd', 'n nn s ss', '''am'' h', '"q''q" hh', 'hh mm', 'hh "x" mm', 'mmm h m', 'C', 'HH:MM', '[hh]', 'yymmdd', 'dd.mm.yyyy', '');
type EMine = class(Exception) constructor Create(c: LongInt; const t: string); end;
 TA = class n: LongInt; constructor Create(const a: array of LongInt); procedure P(const t: string; const a: array of const); virtual; procedure S(c: string); virtual; end;
 TB = class(TA) constructor Create(x: LongInt); procedure P(const t: string; const a: array of const); override; procedure S(c: string); override; end;
constructor EMine.Create(c: LongInt; const t: string); begin inherited CreateFmt('mine %d %s', [c, t]); end;
constructor TA.Create(const a: array of LongInt); var i: LongInt; begin for i in a do n := n + i; end;
procedure TA.P(const t: string; const a: array of const); begin WriteLn(Format(t, a), Length(a)); end; procedure TA.S(c: string); begin WriteLn(c, Length(c)); end;
constructor TB.Create(x: LongInt); begin inherited Create([x, 2 * x, 7]); end;
procedure TB.P(const t: string; const a: array of const); begin inherited P(t, a); inherited P('%s-%d', ['a', n]); inherited P('none', []); end; procedure TB.S(c: string); begin inherited S('c'); inherited S(c + 'x'); end;
var d, e: TDateTime; i: LongInt; b: TB;
begin
  d := EncodeDate(2024, 2, 29) + EncodeTime(13, 5, 9, 7); e := EncodeDate(2023, 12, 3) + EncodeTime(0, 45, 0, 0);
  for i := 0 to High(F) do WriteLn(F[i], ' | ', FormatDateTime(F[i], d), ' | ', FormatDateTime(F[i], e), ' | ', FormatDateTime(F[i], Int(d)));
  try raise EMine.Create(7, 'x') except on x: Exception do WriteLn(x.Message) end;
  b := TB.Create(5); WriteLn(b.n); b.P('%d %d', [1, 2]); b.S('q');
end.
