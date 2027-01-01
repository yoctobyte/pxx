{ SPDX-License-Identifier: Zlib }
unit StrUtils;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Minimal FPC-compatible StrUtils shim (feature-synapse-compile-check —
  ftpsend pulls it). Grown on demand. }

interface

uses sysutils;

function LeftStr(const S: AnsiString; Count: Integer): AnsiString;
function RightStr(const S: AnsiString; Count: Integer): AnsiString;
function MidStr(const S: AnsiString; Start, Count: Integer): AnsiString;
function DupeString(const S: AnsiString; Count: Integer): AnsiString;
function PosEx(const SubStr, S: AnsiString; Offset: Integer): Integer; overload;
function ReverseString(const S: AnsiString): AnsiString;
function IfThen(Cond: Boolean; const ATrue, AFalse: AnsiString): AnsiString; overload;

{ ---- the Ansi* predicate family (FPC/Delphi StrUtils) ----

  Thin wrappers over Pos / CompareText / Copy / StringReplace, but the CONTRACTS
  are not guessable and are measured against FPC 3.2.2 rather than derived:

  - ARGUMENT ORDER on Starts/Ends is (NEEDLE, haystack) — the opposite of the
    reading order most people assume, and the opposite of Contains, which is
    (haystack, needle). Getting it backwards type-checks and silently answers
    the wrong question.
  - AnsiContainsStr(s, '') is **FALSE**, because FPC's Pos('', s) is 0 — where
    AnsiStartsStr('', s) and AnsiEndsStr('', s) are both **TRUE**. So the empty
    needle is not handled uniformly across the family, and it is not an
    oversight to be smoothed over: it is what real code sees.
  - AnsiIndexStr returns **-1** when absent, not 0 — it is an array index, not
    a Pos.
  - AddChar/AddCharR do NOT truncate: a string already longer than the target
    width comes back unchanged.
  - Every ...Str is case-SENSITIVE and its ...Text twin is case-INSENSITIVE.
    ([[feature-lib-strutils-ansi-predicate-family]]) }
function AnsiContainsStr(const AText, ASubText: AnsiString): Boolean;
function AnsiContainsText(const AText, ASubText: AnsiString): Boolean;
function AnsiStartsStr(const ASubText, AText: AnsiString): Boolean;
function AnsiStartsText(const ASubText, AText: AnsiString): Boolean;
function AnsiEndsStr(const ASubText, AText: AnsiString): Boolean;
function AnsiEndsText(const ASubText, AText: AnsiString): Boolean;
function AnsiIndexStr(const AText: AnsiString; const AValues: array of AnsiString): Integer;
function AnsiIndexText(const AText: AnsiString; const AValues: array of AnsiString): Integer;
function AnsiReplaceStr(const AText, AFromText, AToText: AnsiString): AnsiString;
function AnsiReplaceText(const AText, AFromText, AToText: AnsiString): AnsiString;
function AddChar(AChar: Char; const S: AnsiString; N: Integer): AnsiString;
function AddCharR(AChar: Char; const S: AnsiString; N: Integer): AnsiString;

{ ---- the word / delimiter family (FPC StrUtils) ----

  TWO DIFFERENT SPLITTING MODELS live here, and picking the wrong one is the
  trap — they disagree on exactly the input real code has:

  - The WORD functions (WordCount / WordPosition / ExtractWord) treat a RUN of
    delimiters as one separator and skip leading/trailing ones. So
    WordCount('  a  b  ', [' ']) is 2, and there are no empty words, ever.
    This is the "split a command line" model.
  - ExtractDelimited counts FIELDS: every delimiter starts a new one, so
    ExtractDelimited(3, 'a,b,,c', [',']) is the EMPTY string and field 4 is
    'c'. This is the "parse a CSV row" model.

  Reaching for ExtractWord on CSV silently renumbers every field after the
  first empty one. Both measured against FPC 3.2.2.

  Index base: all of these are 1-based, and N=0 is not an error — it returns
  0 / '' (measured). ExtractWord past the end is '' too, not an exception. }
function WordCount(const S: AnsiString; const WordDelims: TSysCharSet): Integer;
function WordPosition(const N: Integer; const S: AnsiString; const WordDelims: TSysCharSet): Integer;
function ExtractWord(N: Integer; const S: AnsiString; const WordDelims: TSysCharSet): AnsiString;
function ExtractWordPos(N: Integer; const S: AnsiString; const WordDelims: TSysCharSet; var Pos: Integer): AnsiString;
function ExtractDelimited(N: Integer; const S: AnsiString; const Delims: TSysCharSet): AnsiString;
function ExtractSubstr(const S: AnsiString; var Pos: Integer; const Delims: TSysCharSet): AnsiString;

{ FPC's SplitString — the `'a,b,,c'.Split(',')` idiom under its function name.
  Field semantics, NOT word semantics: EVERY character of Delimiters is a
  separator, empty fields are KEPT, and the result therefore has
  (number of delimiters found + 1) entries. Measured against FPC 3.2.2:

    SplitString('a,b,,c', ',')  ->  4 items: 'a' 'b' '' 'c'
    SplitString(',a,',     ',')  ->  3 items: ''  'a' ''
    SplitString('',        ',')  ->  1 item : ''            <- not zero
    SplitString('abc',     '')   ->  1 item : 'abc'
    SplitString('a1b2c',   '12') ->  1 item : 'a1b2c'       <- see below

  The last two are the ones that catch people. The second argument is a SET of
  single-character delimiters, so '12' means "split on '1' or on '2'" — but FPC
  3.2.2's SplitString routes through TStringHelper.Split(array of string),
  which treats the argument as ONE multi-character separator, so 'a1b2c' split
  on '12' comes back whole. We reproduce FPC's observed behaviour rather than
  the documented intent, because agreeing with the oracle is the contract; a
  caller who wants per-character splitting has ExtractDelimited. }
function SplitString(const S, Delimiters: AnsiString): TStringArray;

{ ---- the rest of FPC's StrUtils. Results as measured with FPC 3.2.2, but for
  three of its bugs: Numb2USA('-123') is '-123' and not '-,123'; the
  case-insensitive find-all returns, where FPC's never does; StringsReplace
  tries every pattern at every position. ---- }
const
  WordDelimiters: set of AnsiChar = [#0..'/', ':'..'@', '['..'`', '{'..#255];
  DigitChars = ['0'..'9'];
  Brackets = ['(', ')', '[', ']', '{', '}'];
  StdWordDelims = [#0..' ', ',', '.', ';', '/', '\', ':', '''', '"', '`', '(', ')', '[', ']', '{', '}'];
  StdSwitchChars = ['-', '/'];

type
  TStringSearchOption = (soDown, soMatchCase, soWholeWord);
  TStringSearchOptions = set of TStringSearchOption;
  TStringSeachOption = TStringSearchOption;
  TRomanConversionStrictness = (rcsStrict, rcsRelaxed, rcsDontCare);
  TCompareTextProc = function(const AText, AOther: AnsiString): Boolean;
  TSoundexLength = 1..MaxInt;
  TSoundexIntLength = 1..8;
  SizeIntArray = array of SizeInt;
  TRawByteStringArray = array of AnsiString;

function PosEx(const SubStr, S: AnsiString): Integer; overload;
function IfThen(Cond: Boolean; const ATrue: AnsiString): AnsiString; overload;
function LeftBStr(const AText: AnsiString; AByteCount: SizeInt): AnsiString;
function RightBStr(const AText: AnsiString; AByteCount: SizeInt): AnsiString;
function MidBStr(const AText: AnsiString; AByteStart, AByteCount: SizeInt): AnsiString;
function AnsiLeftStr(const AText: AnsiString; ACount: SizeInt): AnsiString;
function AnsiRightStr(const AText: AnsiString; ACount: SizeInt): AnsiString;
function AnsiMidStr(const AText: AnsiString; AStart, ACount: SizeInt): AnsiString;
function AnsiReverseString(const AText: AnsiString): AnsiString;
function StuffString(const AText: AnsiString; AStart, ALength: Cardinal; const ASubText: AnsiString): AnsiString;
function RandomFrom(const AValues: array of AnsiString): AnsiString;
function ReplaceStr(const AText, AFromText, AToText: AnsiString): AnsiString;
function ReplaceText(const AText, AFromText, AToText: AnsiString): AnsiString;
function StartsStr(const ASubText, AText: AnsiString): Boolean;
function StartsText(const ASubText, AText: AnsiString): Boolean;
function EndsStr(const ASubText, AText: AnsiString): Boolean;
function EndsText(const ASubText, AText: AnsiString): Boolean;
function ContainsStr(const AText, ASubText: AnsiString): Boolean;
function ContainsText(const AText, ASubText: AnsiString): Boolean;
function AnsiMatchStr(const AText: AnsiString; const AValues: array of AnsiString): Boolean;
function AnsiMatchText(const AText: AnsiString; const AValues: array of AnsiString): Boolean;
function MatchStr(const AText: AnsiString; const AValues: array of AnsiString): Boolean;
function MatchText(const AText: AnsiString; const AValues: array of AnsiString): Boolean;
function IndexStr(const AText: AnsiString; const AValues: array of AnsiString): Integer;
function IndexText(const AText: AnsiString; const AValues: array of AnsiString): Integer;
{ digits compare as numbers: 'a2' < 'a10' }
function NaturalCompareText(const S1, S2: AnsiString): Integer;
{ every pattern in one pass; without rfReplaceAll only the first match }
function StringsReplace(const S: AnsiString; OldPattern, NewPattern: array of AnsiString; Flags: TReplaceFlags): AnsiString;
function SearchBuf(Buf: PChar; BufLen, SelStart, SelLength: SizeInt; SearchString: AnsiString; Options: TStringSearchOptions): PChar; overload;
function SearchBuf(Buf: PChar; BufLen, SelStart, SelLength: SizeInt; SearchString: AnsiString): PChar; overload;
function FindMatchesBoyerMooreCaseSensitive(const S, OldPattern: AnsiString; out aMatches: SizeIntArray; const aMatchAll: Boolean): Boolean;
function FindMatchesBoyerMooreCaseInSensitive(const S, OldPattern: AnsiString; out aMatches: SizeIntArray; const aMatchAll: Boolean): Boolean;

function Soundex(const AText: AnsiString; ALength: TSoundexLength = 4): AnsiString;
function SoundexInt(const AText: AnsiString; ALength: TSoundexIntLength = 4): Integer;
function DecodeSoundexInt(AValue: Integer): AnsiString;
function SoundexWord(const AText: AnsiString): Word;
function DecodeSoundexWord(AValue: Word): AnsiString;
function SoundexSimilar(const AText, AOther: AnsiString; ALength: TSoundexLength = 4): Boolean;
function SoundexCompare(const AText, AOther: AnsiString; ALength: TSoundexLength = 4): Integer;
function SoundexProc(const AText, AOther: AnsiString): Boolean;
function AnsiResemblesText(const AText, AOther: AnsiString): Boolean;
function ResemblesText(const AText, AOther: AnsiString): Boolean;

function IsEmptyStr(const S: AnsiString; const EmptyChars: TSysCharSet): Boolean;
function DelSpace(const S: AnsiString): AnsiString;
function DelChars(const S: AnsiString; Chr: Char): AnsiString;
function DelSpace1(const S: AnsiString): AnsiString;
function Tab2Space(const S: AnsiString; Numb: Byte): AnsiString;
function NPos(const C: AnsiString; S: AnsiString; N: Integer): SizeInt;
function RPosEx(const Substr, Source: AnsiString; offs: Cardinal): SizeInt; overload;
function RPosEx(C: Char; const Source: AnsiString; offs: Cardinal): SizeInt; overload;
function RPos(const Substr, Source: AnsiString): SizeInt;
function PadLeft(const S: AnsiString; N: Integer): AnsiString; overload;
function PadRight(const S: AnsiString; N: Integer): AnsiString; overload;
function PadCenter(const S: AnsiString; Len: SizeInt): AnsiString;
function Copy2Symb(const S: AnsiString; Symb: Char): AnsiString;
function Copy2SymbDel(var S: AnsiString; Symb: Char): AnsiString;
function Copy2Space(const S: AnsiString): AnsiString;
function Copy2SpaceDel(var S: AnsiString): AnsiString;
function AnsiProperCase(const S: AnsiString; const WordDelims: TSysCharSet): AnsiString;
function IsWordPresent(const W, S: AnsiString; const WordDelims: TSysCharSet): Boolean;
function FindPart(const HelpWilds, InputStr: AnsiString): SizeInt;
function IsWild(InputStr, Wilds: AnsiString; IgnoreCase: Boolean): Boolean;
function XorString(const Key, Src: ShortString): ShortString;
function XorEncode(const Key, Source: AnsiString): AnsiString;
function XorDecode(const Key, Source: AnsiString): AnsiString;
function GetCmdLineArg(const Switch: AnsiString; SwitchChars: TSysCharSet): AnsiString;
function SplitCommandLine(const S: AnsiString): TRawByteStringArray;
function Numb2USA(const S: AnsiString): AnsiString;
function Hex2Dec(const S: AnsiString): LongInt;
function Hex2Dec64(const S: AnsiString): Int64;
function Dec2Numb(N: LongInt; Len, Base: Byte): AnsiString;
function Numb2Dec(S: AnsiString; Base: Byte): LongInt;
function IntToBin(Value: Int64; Digits: Integer): AnsiString; overload;
function IntToBin(Value: LongInt; Digits, Spaces: Integer): AnsiString; overload;
function IntToRoman(Value: LongInt): AnsiString;
function TryRomanToInt(S: AnsiString; out N: LongInt; Strictness: TRomanConversionStrictness = rcsRelaxed): Boolean;
function RomanToInt(const S: AnsiString; Strictness: TRomanConversionStrictness = rcsRelaxed): LongInt;
function RomanToIntDef(const S: AnsiString; const ADefault: LongInt = 0; Strictness: TRomanConversionStrictness = rcsRelaxed): LongInt;
procedure BinToHex(BinValue, HexValue: PChar; BinBufSize: Integer);
function HexToBin(HexValue, BinValue: PChar; BinBufSize: Integer): Integer;
function PosSet(const c: TSysCharSet; const s: AnsiString): SizeInt; overload;
function PosSet(const c: AnsiString; const s: AnsiString): SizeInt; overload;
function PosSetEx(const c: TSysCharSet; const s: AnsiString; count: Integer): SizeInt; overload;
function PosSetEx(const c: AnsiString; const s: AnsiString; count: Integer): SizeInt; overload;
procedure RemoveLeadingChars(var S: AnsiString; const CSet: TSysCharSet);
procedure RemoveTrailingChars(var S: AnsiString; const CSet: TSysCharSet);
procedure RemovePadChars(var S: AnsiString; const CSet: TSysCharSet);
function TrimLeftSet(const S: AnsiString; const CSet: TSysCharSet): AnsiString;
function TrimRightSet(const S: AnsiString; const CSet: TSysCharSet): AnsiString;
function TrimSet(const S: AnsiString; const CSet: TSysCharSet): AnsiString;
function StringReplace(const S, OldPattern, NewPattern: AnsiString; Flags: TReplaceFlags; out aCount: Integer): AnsiString; overload;

const
  AnsiResemblesProc: TCompareTextProc = @SoundexProc;
  ResemblesProc: TCompareTextProc = @SoundexProc;

implementation

{ Delegated: the bodies moved to sysutils, where FPC also declares them
  (sysstrh.inc, "extra functions"). StrUtils keeps its own declarations because
  a consumer that uses only StrUtils must still see them, and because FPC has
  the pair in both units. Unit-qualified so this is a call and not recursion --
  the unqualified name resolves to THIS unit's. }
function LeftStr(const S: AnsiString; Count: Integer): AnsiString;
begin
  Result := sysutils.LeftStr(S, Count);
end;

function RightStr(const S: AnsiString; Count: Integer): AnsiString;
begin
  Result := sysutils.RightStr(S, Count);
end;

function MidStr(const S: AnsiString; Start, Count: Integer): AnsiString;
begin
  Result := Copy(S, Start, Count);
end;

function DupeString(const S: AnsiString; Count: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Count do
    Result := Result + S;
end;

function PosEx(const SubStr, S: AnsiString; Offset: Integer): Integer;
var i, j: Integer; ok: Boolean;
begin
  Result := 0;
  if (Length(SubStr) = 0) or (Offset < 1) then Exit;
  for i := Offset to Length(S) - Length(SubStr) + 1 do
  begin
    ok := True;
    for j := 1 to Length(SubStr) do
      if S[i + j - 1] <> SubStr[j] then
      begin
        ok := False;
        Break;
      end;
    if ok then
    begin
      Result := i;
      Exit;
    end;
  end;
end;

function ReverseString(const S: AnsiString): AnsiString;
var i: Integer;
begin
  SetLength(Result, Length(S));
  for i := 1 to Length(S) do
    Result[i] := S[Length(S) - i + 1];
end;

function AnsiContainsStr(const AText, ASubText: AnsiString): Boolean;
begin
  { Pos('', s) is 0 in FPC, so the empty needle is FALSE here — deliberately
    unlike Starts/Ends below. Measured, not chosen. }
  Result := Pos(ASubText, AText) > 0;
end;

function AnsiContainsText(const AText, ASubText: AnsiString): Boolean;
begin
  Result := Pos(UpperCase(ASubText), UpperCase(AText)) > 0;
end;

function AnsiStartsStr(const ASubText, AText: AnsiString): Boolean;
begin
  { needle first — see the interface note }
  Result := (Length(ASubText) <= Length(AText)) and
            (Copy(AText, 1, Length(ASubText)) = ASubText);
end;

function AnsiStartsText(const ASubText, AText: AnsiString): Boolean;
begin
  Result := (Length(ASubText) <= Length(AText)) and
            (CompareText(Copy(AText, 1, Length(ASubText)), ASubText) = 0);
end;

function AnsiEndsStr(const ASubText, AText: AnsiString): Boolean;
begin
  Result := (Length(ASubText) <= Length(AText)) and
            (Copy(AText, Length(AText) - Length(ASubText) + 1,
                  Length(ASubText)) = ASubText);
end;

function AnsiEndsText(const ASubText, AText: AnsiString): Boolean;
begin
  Result := (Length(ASubText) <= Length(AText)) and
            (CompareText(Copy(AText, Length(AText) - Length(ASubText) + 1,
                              Length(ASubText)), ASubText) = 0);
end;

function AnsiIndexStr(const AText: AnsiString; const AValues: array of AnsiString): Integer;
var i: Integer;
begin
  for i := 0 to High(AValues) do
    if AValues[i] = AText then begin Result := i; Exit; end;
  Result := -1;      { an array index, so absent is -1 and not 0 }
end;

function AnsiIndexText(const AText: AnsiString; const AValues: array of AnsiString): Integer;
var i: Integer;
begin
  for i := 0 to High(AValues) do
    if CompareText(AValues[i], AText) = 0 then begin Result := i; Exit; end;
  Result := -1;
end;

function AnsiReplaceStr(const AText, AFromText, AToText: AnsiString): AnsiString;
begin
  Result := StringReplace(AText, AFromText, AToText, [rfReplaceAll]);
end;

function AnsiReplaceText(const AText, AFromText, AToText: AnsiString): AnsiString;
begin
  Result := StringReplace(AText, AFromText, AToText, [rfReplaceAll, rfIgnoreCase]);
end;

function AddChar(AChar: Char; const S: AnsiString; N: Integer): AnsiString;
begin
  { pads on the LEFT to width N, and never truncates }
  Result := S;
  while Length(Result) < N do Result := AChar + Result;
end;

function AddCharR(AChar: Char; const S: AnsiString; N: Integer): AnsiString;
begin
  Result := S;
  while Length(Result) < N do Result := Result + AChar;
end;

function IfThen(Cond: Boolean; const ATrue, AFalse: AnsiString): AnsiString;
begin
  if Cond then Result := ATrue else Result := AFalse;
end;

{ ---- word family: a RUN of delimiters is one separator ---- }

function WordCount(const S: AnsiString; const WordDelims: TSysCharSet): Integer;
var i, n: Integer;
begin
  Result := 0;
  n := Length(S);
  i := 1;
  while i <= n do
  begin
    while (i <= n) and (S[i] in WordDelims) do Inc(i);
    if i <= n then Inc(Result);
    while (i <= n) and not (S[i] in WordDelims) do Inc(i);
  end;
end;

function WordPosition(const N: Integer; const S: AnsiString; const WordDelims: TSysCharSet): Integer;
var i, sLen, count: Integer;
begin
  Result := 0;
  count := 0;
  sLen := Length(S);
  i := 1;
  { N <= 0 never matches, so the loop exits with 0 — FPC's answer, not an error }
  while (i <= sLen) and (count <> N) do
  begin
    while (i <= sLen) and (S[i] in WordDelims) do Inc(i);
    if i <= sLen then Inc(count);
    if count <> N then
      while (i <= sLen) and not (S[i] in WordDelims) do Inc(i)
    else
      Result := i;
  end;
end;

function ExtractWordPos(N: Integer; const S: AnsiString; const WordDelims: TSysCharSet; var Pos: Integer): AnsiString;
var i, j, sLen: Integer;
begin
  j := 0;
  i := WordPosition(N, S, WordDelims);
  Pos := i;
  if i <> 0 then
  begin
    j := i;
    sLen := Length(S);
    while (j <= sLen) and not (S[j] in WordDelims) do Inc(j);
  end;
  { i = 0 leaves j = 0 too, so the length is 0 and the result is '' }
  Result := Copy(S, i, j - i);
end;

function ExtractWord(N: Integer; const S: AnsiString; const WordDelims: TSysCharSet): AnsiString;
var p: Integer;
begin
  Result := ExtractWordPos(N, S, WordDelims, p);
end;

{ ---- delimiter family: every delimiter starts a new FIELD ---- }

function ExtractDelimited(N: Integer; const S: AnsiString; const Delims: TSysCharSet): AnsiString;
var w, i, sLen: Integer;
begin
  Result := '';
  w := 0;
  i := 1;
  sLen := Length(S);
  while (i <= sLen) and (w <> N) do
  begin
    if S[i] in Delims then
      Inc(w)
    else if (N - 1) = w then
      Result := Result + S[i];
    Inc(i);
  end;
end;

function ExtractSubstr(const S: AnsiString; var Pos: Integer; const Delims: TSysCharSet): AnsiString;
var i, n: Integer;
begin
  n := Length(S);
  i := Pos;
  while (i <= n) and not (S[i] in Delims) do Inc(i);
  Result := Copy(S, Pos, i - Pos);
  { WORD semantics on the advance, not field semantics — measured: FPC skips the
    whole RUN of delimiters, so 'a,b,,c' walked with this yields a, b, c, ''
    and never the empty field between the two commas. Naming it "Substr" while
    ExtractDelimited over the same string yields a, b, '', c is exactly the
    kind of near-miss that reads as a typo and is not one. }
  while (i <= n) and (S[i] in Delims) do Inc(i);
  Pos := i;
end;

function SplitString(const S, Delimiters: AnsiString): TStringArray;
var
  count, start, hit, dlen: Integer;
begin
  dlen := Length(Delimiters);
  if (dlen = 0) or (Length(S) = 0) then
  begin
    { both degenerate cases give ONE element — the whole (possibly empty)
      string — not zero. Measured; a caller that loops `for i := 0 to High(r)`
      sees one pass, which is what makes `SplitString('', ',')` safe. }
    SetLength(Result, 1);
    Result[0] := S;
    Exit;
  end;
  { Delimiters is one MULTI-CHARACTER separator here, not a character set —
    see the interface note; this mirrors FPC 3.2.2's TStringHelper.Split. }
  count := 0;
  SetLength(Result, 0);
  start := 1;
  repeat
    hit := PosEx(Delimiters, S, start);
    if hit = 0 then Break;
    Inc(count);
    SetLength(Result, count);
    Result[count - 1] := Copy(S, start, hit - start);
    start := hit + dlen;
  until False;
  Inc(count);
  SetLength(Result, count);
  Result[count - 1] := Copy(S, start, Length(S) - start + 1);
end;

function PosEx(const SubStr, S: AnsiString): Integer;
begin
  Result := PosEx(SubStr, S, 1);
end;

function IfThen(Cond: Boolean; const ATrue: AnsiString): AnsiString;
begin
  if Cond then Result := ATrue else Result := '';
end;

function LeftBStr(const AText: AnsiString; AByteCount: SizeInt): AnsiString;
begin
  Result := Copy(AText, 1, AByteCount);
end;

function RightBStr(const AText: AnsiString; AByteCount: SizeInt): AnsiString;
begin
  Result := sysutils.RightStr(AText, AByteCount);
end;

function MidBStr(const AText: AnsiString; AByteStart, AByteCount: SizeInt): AnsiString;
begin
  Result := Copy(AText, AByteStart, AByteCount);
end;

function AnsiLeftStr(const AText: AnsiString; ACount: SizeInt): AnsiString;
begin
  Result := Copy(AText, 1, ACount);
end;

function AnsiRightStr(const AText: AnsiString; ACount: SizeInt): AnsiString;
begin
  Result := sysutils.RightStr(AText, ACount);
end;

function AnsiMidStr(const AText: AnsiString; AStart, ACount: SizeInt): AnsiString;
begin
  Result := Copy(AText, AStart, ACount);
end;

function AnsiReverseString(const AText: AnsiString): AnsiString;
begin
  Result := ReverseString(AText);
end;

function StuffString(const AText: AnsiString; AStart, ALength: Cardinal; const ASubText: AnsiString): AnsiString;
begin
  Result := Copy(AText, 1, Int64(AStart) - 1) + ASubText;
  if Int64(AStart) + ALength <= Length(AText) then
    Result := Result + Copy(AText, Int64(AStart) + ALength, Length(AText));
end;

function RandomFrom(const AValues: array of AnsiString): AnsiString;
begin
  if Length(AValues) = 0 then Result := ''
  else Result := AValues[Random(Length(AValues))];
end;

function ReplaceStr(const AText, AFromText, AToText: AnsiString): AnsiString;
begin
  Result := AnsiReplaceStr(AText, AFromText, AToText);
end;

function ReplaceText(const AText, AFromText, AToText: AnsiString): AnsiString;
begin
  Result := AnsiReplaceText(AText, AFromText, AToText);
end;

function StartsStr(const ASubText, AText: AnsiString): Boolean;
begin
  Result := AnsiStartsStr(ASubText, AText);
end;

function StartsText(const ASubText, AText: AnsiString): Boolean;
begin
  Result := AnsiStartsText(ASubText, AText);
end;

function EndsStr(const ASubText, AText: AnsiString): Boolean;
begin
  Result := AnsiEndsStr(ASubText, AText);
end;

function EndsText(const ASubText, AText: AnsiString): Boolean;
begin
  Result := AnsiEndsText(ASubText, AText);
end;

function ContainsStr(const AText, ASubText: AnsiString): Boolean;
begin
  Result := AnsiContainsStr(AText, ASubText);
end;

function ContainsText(const AText, ASubText: AnsiString): Boolean;
begin
  Result := AnsiContainsText(AText, ASubText);
end;

function AnsiMatchStr(const AText: AnsiString; const AValues: array of AnsiString): Boolean;
begin
  Result := AnsiIndexStr(AText, AValues) >= 0;
end;

function AnsiMatchText(const AText: AnsiString; const AValues: array of AnsiString): Boolean;
begin
  Result := AnsiIndexText(AText, AValues) >= 0;
end;

function MatchStr(const AText: AnsiString; const AValues: array of AnsiString): Boolean;
begin
  Result := AnsiIndexStr(AText, AValues) >= 0;
end;

function MatchText(const AText: AnsiString; const AValues: array of AnsiString): Boolean;
begin
  Result := AnsiIndexText(AText, AValues) >= 0;
end;

function IndexStr(const AText: AnsiString; const AValues: array of AnsiString): Integer;
begin
  Result := AnsiIndexStr(AText, AValues);
end;

function IndexText(const AText: AnsiString; const AValues: array of AnsiString): Integer;
begin
  Result := AnsiIndexText(AText, AValues);
end;

function NaturalCompareText(const S1, S2: AnsiString): Integer;
var i, j, a, b, ea, eb, k, tie: Integer; ca, cb: Char;
begin
  i := 1; j := 1; tie := 0;
  while (i <= Length(S1)) and (j <= Length(S2)) do
  begin
    if (S1[i] in ['0'..'9']) and (S2[j] in ['0'..'9']) then
    begin
      a := i; b := j;
      while (a < Length(S1)) and (S1[a] = '0') and (S1[a + 1] in ['0'..'9']) do Inc(a);
      while (b < Length(S2)) and (S2[b] = '0') and (S2[b + 1] in ['0'..'9']) do Inc(b);
      ea := a; eb := b;
      while (ea <= Length(S1)) and (S1[ea] in ['0'..'9']) do Inc(ea);
      while (eb <= Length(S2)) and (S2[eb] in ['0'..'9']) do Inc(eb);
      { without its leading zeros the longer number is the larger }
      if ea - a <> eb - b then
      begin
        if ea - a < eb - b then Result := -1 else Result := 1;
        Exit;
      end;
      for k := 0 to ea - a - 1 do
        if S1[a + k] <> S2[b + k] then
        begin
          if S1[a + k] < S2[b + k] then Result := -1 else Result := 1;
          Exit;
        end;
      if (tie = 0) and (a - i <> b - j) then
        if a - i > b - j then tie := 1 else tie := -1;
      i := ea; j := eb;
    end
    else
    begin
      ca := UpCase(S1[i]); cb := UpCase(S2[j]);
      if ca <> cb then
      begin
        if ca < cb then Result := -1 else Result := 1;
        Exit;
      end;
      Inc(i); Inc(j);
    end;
  end;
  if i <= Length(S1) then Result := 1
  else if j <= Length(S2) then Result := -1
  else Result := tie;
end;

{ Does the text at p (n characters left) start with w? w is upper case already
  when anyCase is set. }
function SuMatchAt(p: PChar; n: SizeInt; const w: AnsiString; anyCase: Boolean): Boolean;
var k: SizeInt;
begin
  Result := False;
  if Length(w) > n then Exit;
  for k := 1 to Length(w) do
    if p[k - 1] <> w[k] then
      if not anyCase or (UpCase(p[k - 1]) <> w[k]) then Exit;
  Result := True;
end;

function StringsReplace(const S: AnsiString; OldPattern, NewPattern: array of AnsiString; Flags: TReplaceFlags): AnsiString;
var i, k, from: SizeInt; hit, anyCase: Boolean; pats: array of AnsiString;
begin
  if Length(OldPattern) <> Length(NewPattern) then
    raise Exception.Create('Amount of search and replace strings don''t match');
  anyCase := rfIgnoreCase in Flags;
  SetLength(pats, Length(OldPattern));
  for k := 0 to High(OldPattern) do
    if anyCase then pats[k] := UpperCase(OldPattern[k]) else pats[k] := OldPattern[k];
  Result := '';
  from := 1;
  i := 1;
  while i <= Length(S) do
  begin
    hit := False;
    for k := 0 to High(pats) do
      if (pats[k] <> '') and SuMatchAt(@S[i], Length(S) - i + 1, pats[k], anyCase) then
      begin
        Result := Result + Copy(S, from, i - from) + NewPattern[k];
        i := i + Length(pats[k]);
        from := i;
        hit := True;
        Break;
      end;
    if not hit then Inc(i)
    else if not (rfReplaceAll in Flags) then Break;
  end;
  Result := Result + Copy(S, from, Length(S));
end;

function SearchBuf(Buf: PChar; BufLen, SelStart, SelLength: SizeInt; SearchString: AnsiString; Options: TStringSearchOptions): PChar;
var i, step, n: SizeInt; anyCase: Boolean;
begin
  Result := nil;
  n := Length(SearchString);
  if (n = 0) or (Buf = nil) or (n > BufLen) then Exit;
  anyCase := not (soMatchCase in Options);
  if anyCase then SearchString := UpperCase(SearchString);
  if soDown in Options then
  begin
    i := SelStart + SelLength; step := 1;
  end
  else
  begin
    { backwards: the match starts before SelStart }
    i := SelStart - 1; step := -1;
    if i > BufLen - n then i := BufLen - n;
  end;
  while (i >= 0) and (i <= BufLen - n) do
  begin
    if SuMatchAt(Buf + i, BufLen - i, SearchString, anyCase) then
      if not (soWholeWord in Options) or
         (((i = 0) or (Buf[i - 1] in WordDelimiters)) and
          ((i + n = BufLen) or (Buf[i + n] in WordDelimiters))) then
      begin
        Result := Buf + i;
        Exit;
      end;
    i := i + step;
  end;
end;

function SearchBuf(Buf: PChar; BufLen, SelStart, SelLength: SizeInt; SearchString: AnsiString): PChar;
begin
  Result := SearchBuf(Buf, BufLen, SelStart, SelLength, SearchString, [soDown]);
end;

{ Horspool's search; matches do not overlap }
function SuFindMatches(const S, pat: AnsiString; out aMatches: SizeIntArray; all, anyCase: Boolean): Boolean;
var skip: array[0..255] of SizeInt; i, k, n, cnt: SizeInt;
begin
  aMatches := nil;
  Result := False;
  n := Length(pat);
  if (n = 0) or (n > Length(S)) then Exit;
  for k := 0 to 255 do skip[k] := n;
  for k := 1 to n - 1 do
  begin
    skip[Ord(pat[k])] := n - k;
    if anyCase then skip[Ord(LowerCase(pat[k]))] := n - k;
  end;
  cnt := 0;
  i := 1;
  while i <= Length(S) - n + 1 do
  begin
    if SuMatchAt(@S[i], n, pat, anyCase) then
    begin
      if cnt = Length(aMatches) then SetLength(aMatches, cnt * 2 + 4);
      aMatches[cnt] := i;
      Inc(cnt);
      if not all then Break;
      i := i + n;
    end
    else
      i := i + skip[Ord(S[i + n - 1])];
  end;
  SetLength(aMatches, cnt);
  Result := cnt > 0;
end;

function FindMatchesBoyerMooreCaseSensitive(const S, OldPattern: AnsiString; out aMatches: SizeIntArray; const aMatchAll: Boolean): Boolean;
begin
  Result := SuFindMatches(S, OldPattern, aMatches, aMatchAll, False);
end;

function FindMatchesBoyerMooreCaseInSensitive(const S, OldPattern: AnsiString; out aMatches: SizeIntArray; const aMatchAll: Boolean): Boolean;
begin
  Result := SuFindMatches(S, UpperCase(OldPattern), aMatches, aMatchAll, True);
end;

function Soundex(const AText: AnsiString; ALength: TSoundexLength): AnsiString;
const codes: array['A'..'Z'] of Char = ('0', '1', '2', '3', '0', '1', '2', '-', '0', '2', '2',
  '4', '5', '5', '0', '1', '2', '6', '2', '3', '0', '1', '-', '2', '0', '2');
var i: Integer; c, last: Char;
begin
  Result := '';
  if AText <> '' then
  begin
    Result := UpCase(AText[1]);
    last := '0';
    i := 2;
    while (i <= Length(AText)) and (Length(Result) < ALength) do
    begin
      c := UpCase(AText[i]);
      { a vowel separates equal codes; H, W and other characters do not }
      if (c >= 'A') and (c <= 'Z') and (codes[c] <> '-') then
      begin
        if (codes[c] <> '0') and (codes[c] <> last) then Result := Result + codes[c];
        last := codes[c];
      end;
      Inc(i);
    end;
  end;
  while Length(Result) < ALength do Result := Result + '0';
end;

{ a letter in base 26, then digits 0..6 in base 7 }
function SuPackSoundex(const c: AnsiString): Integer;
var i: Integer;
begin
  Result := Ord(c[1]) - Ord('A');
  if Length(c) > 1 then Result := Result * 26 + Ord(c[2]) - Ord('0');
  for i := 3 to Length(c) do Result := Result * 7 + Ord(c[i]) - Ord('0');
end;

function SuUnpackSoundex(v, len: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := len downto 3 do
  begin
    Result := Chr(Ord('0') + v mod 7) + Result;
    v := v div 7;
  end;
  if len > 1 then
  begin
    Result := Chr(Ord('0') + v mod 26) + Result;
    v := v div 26;
  end;
  Result := Chr(Ord('A') + v) + Result;
end;

function SoundexInt(const AText: AnsiString; ALength: TSoundexIntLength): Integer;
begin
  if AText = '' then Result := 0
  else Result := SuPackSoundex(Soundex(AText, ALength)) * 9 + ALength;
end;

function DecodeSoundexInt(AValue: Integer): AnsiString;
begin
  if AValue mod 9 = 0 then Result := ''
  else Result := SuUnpackSoundex(AValue div 9, AValue mod 9);
end;

function SoundexWord(const AText: AnsiString): Word;
begin
  if AText = '' then Result := 0
  else Result := SuPackSoundex(Soundex(AText, 4));
end;

function DecodeSoundexWord(AValue: Word): AnsiString;
begin
  Result := SuUnpackSoundex(AValue, 4);
end;

function SoundexSimilar(const AText, AOther: AnsiString; ALength: TSoundexLength): Boolean;
begin
  Result := Soundex(AText, ALength) = Soundex(AOther, ALength);
end;

function SoundexCompare(const AText, AOther: AnsiString; ALength: TSoundexLength): Integer;
begin
  Result := CompareStr(Soundex(AText, ALength), Soundex(AOther, ALength));
  if Result > 0 then Result := 1 else if Result < 0 then Result := -1;
end;

function SoundexProc(const AText, AOther: AnsiString): Boolean;
begin
  Result := SoundexSimilar(AText, AOther, 4);
end;

function AnsiResemblesText(const AText, AOther: AnsiString): Boolean;
begin
  if Assigned(AnsiResemblesProc) then Result := AnsiResemblesProc(AText, AOther)
  else Result := False;
end;

function ResemblesText(const AText, AOther: AnsiString): Boolean;
begin
  if Assigned(ResemblesProc) then Result := ResemblesProc(AText, AOther)
  else Result := False;
end;

function IsEmptyStr(const S: AnsiString; const EmptyChars: TSysCharSet): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 1 to Length(S) do
    if not (S[i] in EmptyChars) then Exit;
  Result := True;
end;

function DelSpace(const S: AnsiString): AnsiString;
begin
  Result := DelChars(S, ' ');
end;

function DelChars(const S: AnsiString; Chr: Char): AnsiString;
var i, n: Integer;
begin
  SetLength(Result, Length(S));
  n := 0;
  for i := 1 to Length(S) do
    if S[i] <> Chr then
    begin
      Inc(n);
      Result[n] := S[i];
    end;
  SetLength(Result, n);
end;

function DelSpace1(const S: AnsiString): AnsiString;
var i, n: Integer;
begin
  SetLength(Result, Length(S));
  n := 0;
  for i := 1 to Length(S) do
    if (S[i] <> ' ') or (i = 1) or (S[i - 1] <> ' ') then
    begin
      Inc(n);
      Result[n] := S[i];
    end;
  SetLength(Result, n);
end;

function Tab2Space(const S: AnsiString; Numb: Byte): AnsiString;
begin
  if Numb = 0 then Numb := 1;
  Result := sysutils.StringReplace(S, #9, StringOfChar(' ', Numb), [rfReplaceAll]);
end;

function NPos(const C: AnsiString; S: AnsiString; N: Integer): SizeInt;
begin
  Result := 0;
  while N > 0 do
  begin
    Result := PosEx(C, S, Result + 1);
    if Result = 0 then Exit;
    Dec(N);
  end;
end;

function RPosEx(C: Char; const Source: AnsiString; offs: Cardinal): SizeInt;
begin
  { 0 past the end, where the one below starts at the end }
  Result := 0;
  if offs > Length(Source) then Exit;
  Result := offs;
  while (Result > 0) and (Source[Result] <> C) do Dec(Result);
end;

function RPosEx(const Substr, Source: AnsiString; offs: Cardinal): SizeInt;
var i, last: SizeInt;
begin
  { the match lies wholly before or at offs }
  Result := 0;
  if (Substr = '') or (Source = '') then Exit;
  last := Length(Source);
  if offs < last then last := offs;
  for i := last - Length(Substr) + 1 downto 1 do
    if SuMatchAt(@Source[i], Length(Substr), Substr, False) then
    begin
      Result := i;
      Exit;
    end;
end;

function RPos(const Substr, Source: AnsiString): SizeInt;
begin
  Result := RPosEx(Substr, Source, Length(Source));
end;

function PadLeft(const S: AnsiString; N: Integer): AnsiString;
begin
  Result := AddChar(' ', S, N);
end;

function PadRight(const S: AnsiString; N: Integer): AnsiString;
begin
  Result := AddCharR(' ', S, N);
end;

function PadCenter(const S: AnsiString; Len: SizeInt): AnsiString;
begin
  Result := S;
  if Length(S) < Len then
    Result := AddCharR(' ', StringOfChar(' ', Len div 2 - Length(S) div 2) + S, Len);   { the odd one goes left when S is odd }
end;

function Copy2Symb(const S: AnsiString; Symb: Char): AnsiString;
var p: Integer;
begin
  p := Pos(Symb, S);
  if p = 0 then Result := S else Result := Copy(S, 1, p - 1);
end;

function Copy2SymbDel(var S: AnsiString; Symb: Char): AnsiString;
begin
  Result := Copy2Symb(S, Symb);
  S := Copy(S, Length(Result) + 2, Length(S));
end;

function Copy2Space(const S: AnsiString): AnsiString;
begin
  Result := Copy2Symb(S, ' ');
end;

function Copy2SpaceDel(var S: AnsiString): AnsiString;
begin
  Result := Copy2SymbDel(S, ' ');
end;

function AnsiProperCase(const S: AnsiString; const WordDelims: TSysCharSet): AnsiString;
var i: Integer;
begin
  Result := LowerCase(S);
  for i := 1 to Length(Result) do
    if ((i = 1) or (Result[i - 1] in WordDelims)) and not (Result[i] in WordDelims) then
      Result[i] := UpCase(Result[i]);
end;

function IsWordPresent(const W, S: AnsiString; const WordDelims: TSysCharSet): Boolean;
var i: Integer;
begin
  Result := True;
  for i := 1 to WordCount(S, WordDelims) do
    if ExtractWord(i, S, WordDelims) = W then Exit;
  Result := False;
end;

function FindPart(const HelpWilds, InputStr: AnsiString): SizeInt;
var i, k: SizeInt;
begin
  Result := 0;
  if HelpWilds = '' then Exit;
  for i := 1 to Length(InputStr) - Length(HelpWilds) + 1 do
  begin
    k := 1;
    while (k <= Length(HelpWilds)) and
          ((HelpWilds[k] = '?') or (HelpWilds[k] = InputStr[i + k - 1])) do Inc(k);
    if k > Length(HelpWilds) then
    begin
      Result := i;
      Exit;
    end;
  end;
end;

function IsWild(InputStr, Wilds: AnsiString; IgnoreCase: Boolean): Boolean;
var i, w, star, mark: SizeInt;
begin
  if IgnoreCase then
  begin
    InputStr := UpperCase(InputStr);
    Wilds := UpperCase(Wilds);
  end;
  i := 1; w := 1; star := 0; mark := 0;
  while i <= Length(InputStr) do
    if (w <= Length(Wilds)) and (Wilds[w] = '*') then
    begin
      star := w; mark := i;
      Inc(w);
    end
    else if (w <= Length(Wilds)) and ((Wilds[w] = '?') or (Wilds[w] = InputStr[i])) then
    begin
      Inc(i); Inc(w);
    end
    else if star > 0 then
    begin
      { let the last star take one character more }
      Inc(mark);
      i := mark; w := star + 1;
    end
    else
    begin
      Result := False;
      Exit;
    end;
  while (w <= Length(Wilds)) and (Wilds[w] = '*') do Inc(w);
  Result := w > Length(Wilds);
end;

function XorString(const Key, Src: ShortString): ShortString;
var i: Integer;
begin
  Result := Src;
  if Length(Key) > 0 then
    for i := 1 to Length(Src) do
      Result[i] := Chr(Ord(Key[1 + (i - 1) mod Length(Key)]) xor Ord(Src[i]));
end;

function SuXor(const Key, S: AnsiString): AnsiString;
var i: Integer;
begin
  SetLength(Result, Length(S));
  for i := 1 to Length(S) do
    if Key = '' then Result[i] := S[i]
    else Result[i] := Chr(Ord(Key[1 + (i - 1) mod Length(Key)]) xor Ord(S[i]));
end;

function XorEncode(const Key, Source: AnsiString): AnsiString;
var i: Integer; t: AnsiString;
begin
  t := SuXor(Key, Source);
  Result := '';
  for i := 1 to Length(t) do Result := Result + LowerCase(IntToHex(Ord(t[i]), 2));
end;

function XorDecode(const Key, Source: AnsiString): AnsiString;
var i: Integer; t: AnsiString;
begin
  t := '';
  for i := 0 to Length(Source) div 2 - 1 do
    t := t + Chr(StrToIntDef('$' + Copy(Source, i * 2 + 1, 2), Ord(' ')));
  Result := SuXor(Key, t);
end;

function GetCmdLineArg(const Switch: AnsiString; SwitchChars: TSysCharSet): AnsiString;
var i: Integer; s: AnsiString;
begin
  Result := '';
  for i := 1 to ParamCount - 1 do
  begin
    s := ParamStr(i);
    if (Length(s) > 0) and ((SwitchChars = []) or ((s[1] in SwitchChars) and (Length(s) > 1))) then
    begin
      if SwitchChars <> [] then s := Copy(s, 2, Length(s));
      if CompareText(s, Switch) = 0 then
      begin
        Result := ParamStr(i + 1);
        Exit;
      end;
    end;
  end;
end;

function SplitCommandLine(const S: AnsiString): TRawByteStringArray;
var i: Integer; w: AnsiString; q: Char;
begin
  Result := nil;
  w := '';
  q := #0;
  for i := 1 to Length(S) + 1 do
    if (i > Length(S)) or ((q = #0) and (S[i] in [' ', #9, #10, #13])) then
    begin
      if w <> '' then
      begin
        SetLength(Result, Length(Result) + 1);
        Result[High(Result)] := w;
      end;
      w := '';
    end
    else if q <> #0 then
    begin
      if S[i] = q then q := #0 else w := w + S[i];
    end
    else if (S[i] = '"') or (S[i] = '''') then q := S[i]
    else w := w + S[i];
end;

function Numb2USA(const S: AnsiString): AnsiString;
var i: Integer;
begin
  Result := S;
  i := Length(S) - 2;
  while (i > 1) and not ((i = 2) and (S[1] = '-')) do
  begin
    Insert(',', Result, i);
    i := i - 3;
  end;
end;

function Hex2Dec(const S: AnsiString): LongInt;
begin
  Result := LongInt(Hex2Dec64(S));
end;

function Hex2Dec64(const S: AnsiString): Int64;
begin
  if Copy(S, 1, 1) = '$' then Result := StrToInt64(S)
  else Result := StrToInt64('$' + S);
end;

function Dec2Numb(N: LongInt; Len, Base: Byte): AnsiString;
var v: Int64; d: Integer;
begin
  Result := '';
  v := Cardinal(N);
  if Base >= 2 then
    repeat
      d := v mod Base;
      if d < 10 then Result := Chr(Ord('0') + d) + Result
      else Result := Chr(Ord('A') + d - 10) + Result;
      v := v div Base;
    until v = 0;
  while Length(Result) < Len do Result := '0' + Result;
end;

function Numb2Dec(S: AnsiString; Base: Byte): LongInt;
var i, d: Integer; c: Char;
begin
  Result := 0;
  for i := 1 to Length(S) do
  begin
    c := UpCase(S[i]);
    if c > '9' then d := Ord(c) - Ord('A') + 10 else d := Ord(c) - Ord('0');
    Result := Result * Base + d;
  end;
end;

function IntToBin(Value: Int64; Digits: Integer): AnsiString;
var i: Integer;
begin
  if Digits < 0 then Digits := 0;
  SetLength(Result, Digits);
  for i := Digits downto 1 do
  begin
    Result[i] := Chr(Ord('0') + (Value and 1));
    Value := Value shr 1;
  end;
end;

function IntToBin(Value: LongInt; Digits, Spaces: Integer): AnsiString;
var i, n: Integer; b: AnsiString;
begin
  if Digits > 32 then Digits := 32;
  b := IntToBin(Int64(Value), Digits);
  Result := '';
  n := Length(b);
  for i := 1 to n do
  begin
    { groups count from the right }
    if (i > 1) and (Spaces > 0) and ((n - i + 1) mod Spaces = 0) then Result := Result + ' ';
    Result := Result + b[i];
  end;
end;

const
  RomanValue: array[0..12] of Integer = (1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1);
  RomanText: array[0..12] of string[2] = ('M', 'CM', 'D', 'CD', 'C', 'XC', 'L', 'XL', 'X', 'IX', 'V', 'IV', 'I');

function IntToRoman(Value: LongInt): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 0 to 12 do
    while Value >= RomanValue[i] do
    begin
      Result := Result + RomanText[i];
      Value := Value - RomanValue[i];
    end;
end;

function TryRomanToInt(S: AnsiString; out N: LongInt; Strictness: TRomanConversionStrictness): Boolean;
var i, k, v, next, most: Integer;

  function Digit(c: Char): Integer;
  begin
    case c of
      'I': Result := 1;
      'V': Result := 5;
      'X': Result := 10;
      'L': Result := 50;
      'C': Result := 100;
      'D': Result := 500;
      'M': Result := 1000;
    else
      Result := 0;
    end;
  end;

begin
  S := UpperCase(Trim(S));
  N := 0;
  Result := False;
  if Strictness = rcsDontCare then
  begin
    next := 0;
    for i := Length(S) downto 1 do
    begin
      v := Digit(S[i]);
      if v = 0 then begin N := 0; Exit; end;
      if v < next then N := N - v else N := N + v;
      next := v;
    end;
    Result := True;
    Exit;
  end;
  { largest first; a unit at most three times (four when relaxed), a pair or a
    five once, and nothing of the same decade after a pair }
  i := 1;
  k := 0;
  while k <= 12 do
  begin
    if k mod 2 = 1 then most := 1
    else if k mod 4 = 2 then most := 1
    else if Strictness = rcsStrict then most := 3
    else if k = 0 then most := MaxInt
    else most := 4;
    v := 0;
    while (v < most) and (i <= Length(S)) and (Copy(S, i, Length(RomanText[k])) = RomanText[k]) do
    begin
      N := N + RomanValue[k];
      i := i + Length(RomanText[k]);
      Inc(v);
    end;
    if (v > 0) and (k mod 4 = 1) then k := k + 4        { 900: go to 90 }
    else if (v > 0) and (k mod 4 = 3) then k := k + 2   { 400: go to 90 }
    else Inc(k);
  end;
  Result := i > Length(S);
  if not Result then N := 0;
end;

function RomanToInt(const S: AnsiString; Strictness: TRomanConversionStrictness): LongInt;
begin
  if not TryRomanToInt(S, Result, Strictness) then
    raise EConvertError.Create(S + ' is not a valid Roman numeral');
end;

function RomanToIntDef(const S: AnsiString; const ADefault: LongInt; Strictness: TRomanConversionStrictness): LongInt;
begin
  if not TryRomanToInt(S, Result, Strictness) then Result := ADefault;
end;

procedure BinToHex(BinValue, HexValue: PChar; BinBufSize: Integer);
const digits: array[0..15] of Char = '0123456789ABCDEF';
var i: Integer;
begin
  for i := 0 to BinBufSize - 1 do
  begin
    HexValue[i * 2] := digits[Ord(BinValue[i]) shr 4];
    HexValue[i * 2 + 1] := digits[Ord(BinValue[i]) and 15];
  end;
end;

function HexToBin(HexValue, BinValue: PChar; BinBufSize: Integer): Integer;

  function Nibble(c: Char): Integer;
  begin
    case c of
      '0'..'9': Result := Ord(c) - Ord('0');
      'A'..'F': Result := Ord(c) - Ord('A') + 10;
      'a'..'f': Result := Ord(c) - Ord('a') + 10;
    else
      Result := -1;
    end;
  end;

var hi, lo: Integer;
begin
  { the number of bytes stored; stops at the first character that is no digit }
  Result := 0;
  while Result < BinBufSize do
  begin
    hi := Nibble(HexValue[Result * 2]);
    if hi < 0 then Exit;
    lo := Nibble(HexValue[Result * 2 + 1]);
    if lo < 0 then Exit;
    BinValue[Result] := Chr(hi * 16 + lo);
    Inc(Result);
  end;
end;

function SuCharsOf(const c: AnsiString): TSysCharSet;
var i: Integer;
begin
  Result := [];
  for i := 1 to Length(c) do Include(Result, c[i]);
end;

function PosSetEx(const c: TSysCharSet; const s: AnsiString; count: Integer): SizeInt;
var i: Integer;
begin
  Result := 0;
  if count < 1 then Exit;
  for i := count to Length(s) do
    if s[i] in c then
    begin
      Result := i;
      Exit;
    end;
end;

function PosSetEx(const c: AnsiString; const s: AnsiString; count: Integer): SizeInt;
begin
  Result := PosSetEx(SuCharsOf(c), s, count);
end;

function PosSet(const c: TSysCharSet; const s: AnsiString): SizeInt;
begin
  Result := PosSetEx(c, s, 1);
end;

function PosSet(const c: AnsiString; const s: AnsiString): SizeInt;
begin
  Result := PosSetEx(SuCharsOf(c), s, 1);
end;

function TrimLeftSet(const S: AnsiString; const CSet: TSysCharSet): AnsiString;
var i: Integer;
begin
  i := 1;
  while (i <= Length(S)) and (S[i] in CSet) do Inc(i);
  Result := Copy(S, i, Length(S));
end;

function TrimRightSet(const S: AnsiString; const CSet: TSysCharSet): AnsiString;
var i: Integer;
begin
  i := Length(S);
  while (i > 0) and (S[i] in CSet) do Dec(i);
  Result := Copy(S, 1, i);
end;

function TrimSet(const S: AnsiString; const CSet: TSysCharSet): AnsiString;
begin
  Result := TrimLeftSet(TrimRightSet(S, CSet), CSet);
end;

procedure RemoveLeadingChars(var S: AnsiString; const CSet: TSysCharSet);
begin
  S := TrimLeftSet(S, CSet);
end;

procedure RemoveTrailingChars(var S: AnsiString; const CSet: TSysCharSet);
begin
  S := TrimRightSet(S, CSet);
end;

procedure RemovePadChars(var S: AnsiString; const CSet: TSysCharSet);
begin
  S := TrimSet(S, CSet);
end;

function StringReplace(const S, OldPattern, NewPattern: AnsiString; Flags: TReplaceFlags; out aCount: Integer): AnsiString;
var m: SizeIntArray;
begin
  aCount := 0;
  if rfIgnoreCase in Flags then FindMatchesBoyerMooreCaseInSensitive(S, OldPattern, m, rfReplaceAll in Flags)
  else FindMatchesBoyerMooreCaseSensitive(S, OldPattern, m, rfReplaceAll in Flags);
  aCount := Length(m);
  Result := sysutils.StringReplace(S, OldPattern, NewPattern, Flags);
end;

end.
