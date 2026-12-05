{ A UNIT that calls Utf8ToUnicode with no `uses`, as FPC widestr.pas:229
  does: the per-unit token scan has to pull builtinwide for it, because the
  program's own tokens never name it. Used by
  utf8tounicode_from_a_unit_only.pas. }
unit utf8_pull_unit;
{$mode objfpc}
interface
function decode(const s: AnsiString): longint;
implementation
function decode(const s: AnsiString): longint;
var d: array[0..15] of unicodechar;
begin
  Result := Utf8ToUnicode(@d[0], 16, PAnsiChar(s), Length(s)) * 1000 + Ord(d[1]);
end;
end.
