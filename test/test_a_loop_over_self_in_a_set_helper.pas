{ for C in Self in a helper of a set type. }
{$mode delphi}
{$modeswitch typehelpers}
uses SysUtils;
type TSetHelper = record helper for TSysCharSet function Count: Integer; function Str: string; end;
TE = (a, b, c); TES = set of TE; TEH = record helper for TES function N: Integer; end; TBs = set of Byte; TBH = record helper for TBs function Sum: Integer; end;
function TSetHelper.Count: Integer; var C: AnsiChar; begin Result := 0; for C in Self do Inc(Result); end;
function TSetHelper.Str: string; var C: AnsiChar; begin Result := ''; for C := #0 to #255 do if C in Self then Result := Result + C; end;
function TEH.N: Integer; var x: TE; begin Result := 0; for x in Self do Result := Result * 10 + Ord(x) + 1; end;
function TBH.Sum: Integer; var x: Byte; begin Result := 0; for x in Self do Result := Result + x; end;
var s: TSysCharSet; e: TES; bs: TBs; begin s := ['a'..'e', '0']; WriteLn(s.Count, s.Str); e := [TE.a, TE.c]; WriteLn(e.N); bs := [1, 200, 7]; WriteLn(bs.Sum); end.
