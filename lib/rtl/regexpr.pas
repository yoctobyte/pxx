{ SPDX-License-Identifier: Zlib }
unit RegExpr;
{ TRegExpr, FPC's regular expression class by its interface, over the engine of
  unit regex. A pattern is rewritten into the engine's syntax first: what differs
  is `$` (the very end, unless M), modifiers in the middle, \x with braces, and
  the G modifier. Accepted beyond fpc 3.2.2: lookaround, named groups, a repeat
  of what can be empty. A character is a byte. feature-p-regexpr-unit }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes, regex;

type
  RegExprString = string;
  REChar = Char;
  PRegExprChar = PChar;

const
  EscChar = '\';
  RegExprModifierI: Boolean = False;
  RegExprModifierR: Boolean = True;
  RegExprModifierS: Boolean = True;
  RegExprModifierG: Boolean = True;
  RegExprModifierM: Boolean = False;
  RegExprModifierX: Boolean = False;
  RegExprUseOsLineEndOnReplace: Boolean = True;
  RegExprReplaceLineBreak: string = sLineBreak;
  RegExprSpaceChars: RegExprString = ' '#9#10#13#12;
  RegExprWordChars: RegExprString =
    '0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_';
  RegExprLineSeparators: RegExprString = #13#10;
  RegExprLinePairedSeparator: RegExprString = #13#10;

type
  TRegExpr = class;

  TRegExprReplaceFunction = function(ARegExpr: TRegExpr): string of object;

  TRegExprModifiers = record
    I, R, S, G, M, X: Boolean;
  end;

  TRegExpr = class
  private
    FExpr, FInput, FWordChars, FSpaceChars, FLineSeps, FLinePair: RegExprString;
    FMods: TRegExprModifiers;
    FRe: TRegex;
    FMatch: TReMatch;
    FCompiled, FHaveExec, FOsLineEnd: Boolean;
    FReplaceLineEnd: string;
    FLastError, FErrorPos: Integer;
    procedure SetExpr(const v: RegExprString);
    procedure SetInput(const v: RegExprString);
    procedure SetOsLineEnd(v: Boolean);
    procedure SetWordChars(const v: RegExprString);
    procedure SetSpaceChars(const v: RegExprString);
    function GetModStr: RegExprString;
    procedure SetModStr(const v: RegExprString);
    function GetMod(i: Integer): Boolean;
    procedure SetMod(i: Integer; v: Boolean);
    function GetCount: Integer;
    function GetPos0(i: Integer): Integer;
    function GetLen(i: Integer): Integer;
    function GetMatch(i: Integer): RegExprString;
    function Translate: RegExprString;
    function Search(from: Integer; once: Boolean): Boolean;
  protected
    procedure Error(AErrorID: Integer); virtual;
  public
    constructor Create; overload;
    constructor Create(const AExpression: RegExprString); overload;
    class function VersionMajor: Integer;
    class function VersionMinor: Integer;
    procedure Compile;
    function Exec(const AInputString: RegExprString): Boolean; overload;
    function Exec: Boolean; overload;
    function Exec(AOffset: Integer): Boolean; overload;
    function ExecNext: Boolean;
    function ExecPos(AOffset: Integer = 1): Boolean; overload;
    function ExecPos(AOffset: Integer; ATryOnce: Boolean): Boolean; overload;
    function Substitute(const ATemplate: RegExprString): RegExprString;
    procedure Split(const AInputStr: RegExprString; APieces: TStrings);
    function Replace(const AInputStr, AReplaceStr: RegExprString;
                     AUseSubstitution: Boolean = False): RegExprString; overload;
    function Replace(const AInputStr: RegExprString;
                     AReplaceFunc: TRegExprReplaceFunction): RegExprString; overload;
    function ReplaceEx(const AInputStr: RegExprString;
                       AReplaceFunc: TRegExprReplaceFunction): RegExprString;
    function LastError: Integer;
    function ErrorMsg(AErrorID: Integer): RegExprString; virtual;
    property Expression: RegExprString read FExpr write SetExpr;
    property InputString: RegExprString read FInput write SetInput;
    property ModifierStr: RegExprString read GetModStr write SetModStr;
    property ModifierI: Boolean index 1 read GetMod write SetMod;
    property ModifierR: Boolean index 2 read GetMod write SetMod;
    property ModifierS: Boolean index 3 read GetMod write SetMod;
    property ModifierG: Boolean index 4 read GetMod write SetMod;
    property ModifierM: Boolean index 5 read GetMod write SetMod;
    property ModifierX: Boolean index 6 read GetMod write SetMod;
    property SubExprMatchCount: Integer read GetCount;
    property MatchPos[Idx: Integer]: Integer read GetPos0;
    property MatchLen[Idx: Integer]: Integer read GetLen;
    property Match[Idx: Integer]: RegExprString read GetMatch;
    property CompilerErrorPos: Integer read FErrorPos;
    property SpaceChars: RegExprString read FSpaceChars write SetSpaceChars;
    property WordChars: RegExprString read FWordChars write SetWordChars;
    property LineSeparators: RegExprString read FLineSeps write FLineSeps;
    property UseOsLineEndOnReplace: Boolean read FOsLineEnd write SetOsLineEnd;
    property ReplaceLineEnd: string read FReplaceLineEnd write FReplaceLineEnd;
    property LinePairedSeparator: RegExprString read FLinePair write FLinePair;
  end;

  ERegExpr = class(Exception)
  public
    ErrorCode, CompilerErrorPos: Integer;
  end;

  TRegexReplaceOption = (rroModifierI, rroModifierR, rroModifierS, rroModifierG,
                         rroModifierM, rroModifierX, rroUseSubstitution, rroUseOsLineEnd);
  TRegexReplaceOptions = set of TRegexReplaceOption;

function ExecRegExpr(const ARegExpr, AInputStr: RegExprString): Boolean;
procedure SplitRegExpr(const ARegExpr, AInputStr: RegExprString; APieces: TStrings);
function ReplaceRegExpr(const ARegExpr, AInputStr, AReplaceStr: RegExprString;
                        AUseSubstitution: Boolean = False): RegExprString; overload;
function ReplaceRegExpr(const ARegExpr, AInputStr, AReplaceStr: RegExprString;
                        Options: TRegexReplaceOptions): RegExprString; overload;
function QuoteRegExprMetaChars(const AStr: RegExprString): RegExprString;

implementation

const
  reeOk = 0;
  reeUnmatched = 103;
  reeUnmatchedClose = 104;
  reeNested = 107;
  reeRange = 109;
  reeUnmatchedSet = 113;
  reeNothing = 115;
  reeTrailing = 116;
  reeBraces = 121;
  reeMinMax = 124;
  reeModifier = 127;
  reeOther = 128;
  reeNoExpr = 1003;
  reeNoExec = 1004;
  reeBadOffset = 1005;

constructor TRegExpr.Create;
begin
  inherited Create;
  FMods.I := RegExprModifierI; FMods.R := RegExprModifierR; FMods.S := RegExprModifierS;
  FMods.G := RegExprModifierG; FMods.M := RegExprModifierM; FMods.X := RegExprModifierX;
  UseOsLineEndOnReplace := RegExprUseOsLineEndOnReplace;
  FWordChars := RegExprWordChars;
  FSpaceChars := RegExprSpaceChars;
  FLineSeps := RegExprLineSeparators;
  FLinePair := RegExprLinePairedSeparator;
end;

constructor TRegExpr.Create(const AExpression: RegExprString);
begin
  Create;
  Expression := AExpression;
end;

class function TRegExpr.VersionMajor: Integer;
begin
  Result := 0;
end;

class function TRegExpr.VersionMinor: Integer;
begin
  Result := 987;
end;

procedure TRegExpr.SetExpr(const v: RegExprString);
begin
  FExpr := v;
  FCompiled := False;
  FHaveExec := False;
  FMatch.matched := False;
end;

procedure TRegExpr.SetInput(const v: RegExprString);
begin
  FInput := v;
  FHaveExec := False;
  FMatch.matched := False;
end;

procedure TRegExpr.SetOsLineEnd(v: Boolean);
begin
  FOsLineEnd := v;
  if v then FReplaceLineEnd := RegExprReplaceLineBreak else FReplaceLineEnd := #10;
end;

procedure TRegExpr.SetWordChars(const v: RegExprString);
begin
  FWordChars := v;
  FCompiled := False;
end;

procedure TRegExpr.SetSpaceChars(const v: RegExprString);
begin
  FSpaceChars := v;
  FCompiled := False;
end;

function TRegExpr.GetMod(i: Integer): Boolean;
begin
  case i of
    1: Result := FMods.I;
    2: Result := FMods.R;
    3: Result := FMods.S;
    4: Result := FMods.G;
    5: Result := FMods.M;
  else Result := FMods.X;
  end;
end;

procedure TRegExpr.SetMod(i: Integer; v: Boolean);
begin
  if GetMod(i) = v then Exit;
  case i of
    1: FMods.I := v;
    2: FMods.R := v;
    3: FMods.S := v;
    4: FMods.G := v;
    5: FMods.M := v;
  else FMods.X := v;
  end;
  FCompiled := False;
end;

function TRegExpr.GetModStr: RegExprString;
const Letters: string = 'irsgmx'; Order: string = 'gsrimx';
var i: Integer; off: RegExprString;
begin
  Result := ''; off := '';
  for i := 1 to 6 do
    if GetMod(Pos(Order[i], Letters)) then Result := Result + Order[i]
    else off := off + Order[i];
  if off <> '' then Result := Result + '-' + off;
end;

procedure TRegExpr.SetModStr(const v: RegExprString);
var i, k: Integer; on1: Boolean;
begin
  on1 := True;
  for i := 1 to Length(v) do
    if v[i] = '-' then on1 := False
    else
    begin
      k := Pos(v[i], 'irsgmx');
      if k = 0 then Error(reeModifier);
      SetMod(k, on1);
    end;
end;

function TRegExpr.ErrorMsg(AErrorID: Integer): RegExprString;
begin
  case AErrorID of
    reeOk: Result := 'No errors';
    100: Result := 'TRegExpr compile: null argument';
    reeUnmatched, reeUnmatchedClose: Result := 'TRegExpr compile: ParseReg: unmatched ()';
    reeNested: Result := 'TRegExpr compile: nested *?+';
    reeRange: Result := 'TRegExpr compile: invalid [] range';
    reeUnmatchedSet: Result := 'TRegExpr compile: unmatched []';
    reeNothing: Result := 'TRegExpr compile: ?+*{ follows nothing';
    reeTrailing: Result := 'TRegExpr compile: trailing \';
    reeBraces: Result := 'TRegExpr compile: incorrect {} braces';
    reeMinMax: Result := 'TRegExpr compile: braces {} min param greater then max';
    reeModifier: Result := 'TRegExpr compile: unrecognized modifier';
    reeOther: Result := 'TRegExpr compile: ' + FRe.error;
    reeNoExpr: Result := 'TRegExpr exec: empty expression';
    reeNoExec: Result := 'TRegExpr exec: ExecNext without Exec(Pos)';
    reeBadOffset: Result := 'TRegExpr exec: invalid offset';
  else Result := 'Unknown error';
  end;
end;

procedure TRegExpr.Error(AErrorID: Integer);
var e: ERegExpr; msg: string;
begin
  FLastError := AErrorID;
  msg := ErrorMsg(AErrorID);
  if AErrorID < 1000 then msg := msg + ' (pos ' + IntToStr(FErrorPos) + ')'
  else FErrorPos := 0;
  e := ERegExpr.Create(msg);
  e.ErrorCode := AErrorID;
  e.CompilerErrorPos := FErrorPos;
  raise e;
end;

function TRegExpr.LastError: Integer;
begin
  Result := FLastError;
  FLastError := reeOk;
end;

{ ------------------------------------------------------- into regex's syntax --- }

function SetOf(const chars: RegExprString; inside: Boolean): RegExprString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(chars) do
  begin
    if chars[i] in ['\', ']', '[', '^', '-', '&', '~', '|'] then Result := Result + '\';
    Result := Result + chars[i];
  end;
  if not inside then Result := '[' + Result + ']';
end;

type
  TLevel = record
    was, now: TRegExprModifiers;   { before the group; here }
    wrapped: Integer;              { groups opened for modifiers }
  end;

function ModText(const m: TRegExprModifiers): RegExprString;
{ i, s and x go to the engine; m only turns `^` and `$`, done here }
var off: RegExprString;
begin
  Result := '(?'; off := '';
  if m.I then Result := Result + 'i' else off := off + 'i';
  if m.S then Result := Result + 's' else off := off + 's';
  if m.X then Result := Result + 'x' else off := off + 'x';
  if off <> '' then Result := Result + '-' + off;
  Result := Result + ':';
end;

function TRegExpr.Translate: RegExprString;
var
  src, t: RegExprString; p, n, k, depth, q: Integer; lev: array of TLevel; c: Char;
  on1, atom: Boolean;

  procedure Bad(id, at: Integer);
  begin
    FErrorPos := at;
    Error(id);
  end;

  procedure Escape(inside: Boolean);
  { src[p] is the backslash }
  begin
    if p = n then Bad(reeTrailing, n);
    Inc(p);
    case src[p] of
      'x':
        if (p < n) and (src[p + 1] = '{') then
        begin
          k := p + 2; q := 0;
          while (k <= n) and (src[k] in ['0'..'9', 'a'..'f', 'A'..'F']) do
          begin
            q := (q * 16 + StrToInt('$' + src[k])) and $FF;
            Inc(k);
          end;
          if (k > n) or (src[k] <> '}') then Bad(reeBraces, k);
          t := t + '\x' + LowerCase(IntToHex(q, 2));
          p := k;
        end
        else t := t + '\x';
      'w': if FWordChars = RegExprWordChars then t := t + '\w' else t := t + SetOf(FWordChars, inside);
      's': if FSpaceChars = RegExprSpaceChars then t := t + '\s' else t := t + SetOf(FSpaceChars, inside);
      'e': t := t + '\x1b';
      'z': t := t + '\Z';
      'A', 'b', 'B', 'd', 'D', 'W', 'S', 'Z', 'n', 'r', 't', 'f', 'a', 'v', '0'..'9': t := t + '\' + src[p];
      'g'..'m', 'o'..'q', 'u', 'y', 'c', 'C', 'E'..'R', 'T'..'V', 'X', 'Y': t := t + src[p];
    else t := t + '\' + src[p];
    end;
    Inc(p);
  end;

begin
  src := FExpr; n := Length(src); p := 1; t := ''; depth := 0; atom := False;
  SetLength(lev, 1);
  lev[0].was := FMods; lev[0].now := FMods; lev[0].wrapped := 0;
  while p <= n do
  begin
    c := src[p];
    if lev[depth].now.X and ((c in [' ', #9, #10, #13]) or (c = '#')) then
    begin
      if c = '#' then
        while (p <= n) and (src[p] <> #10) do Inc(p)
      else Inc(p);
      Continue;
    end;
    case c of
      '\': begin Escape(False); atom := True; end;
      '[':
        begin
          k := p;
          t := t + '['; Inc(p);
          if (p <= n) and (src[p] = '^') then begin t := t + '^'; Inc(p); end;
          if (p <= n) and (src[p] = ']') then begin t := t + '\]'; Inc(p); end;
          while (p <= n) and (src[p] <> ']') do
            if src[p] = '\' then Escape(True)
            else
            begin
              if (p + 2 <= n) and (src[p + 1] = '-') and not (src[p + 2] in [']', '\']) and
                 (src[p + 2] < src[p]) then Bad(reeRange, p + 1);
              if src[p] in ['[', '&', '~', '|'] then t := t + '\';
              t := t + src[p];
              Inc(p);
            end;
          if p > n then Bad(reeUnmatchedSet, n);
          t := t + ']'; Inc(p);
          atom := True;
        end;
      '(':
        begin
          if (p + 1 <= n) and (src[p + 1] = '?') then
          begin
            if (p + 2 <= n) and (src[p + 2] = '#') then
            begin
              while (p <= n) and (src[p] <> ')') do Inc(p);
              Inc(p);
              Continue;
            end;
            if (p + 2 <= n) and (src[p + 2] in ['i', 'r', 's', 'g', 'm', 'x', '-']) then
            begin
              k := p + 2; on1 := True;
              if depth = Length(lev) then SetLength(lev, depth + 1);
              while (k <= n) and not (src[k] in [')', ':']) do
              begin
                case src[k] of
                  '-': on1 := False;
                  'i': lev[depth].now.I := on1;
                  'r': lev[depth].now.R := on1;
                  's': lev[depth].now.S := on1;
                  'g': lev[depth].now.G := on1;
                  'm': lev[depth].now.M := on1;
                  'x': lev[depth].now.X := on1;
                else Bad(reeModifier, k);
                end;
                Inc(k);
              end;
              if (k > n) or (src[k] = ':') then Bad(reeModifier, k);
              t := t + ModText(lev[depth].now);
              Inc(lev[depth].wrapped);
              p := k + 1;
              atom := False;
              Continue;
            end;
            if (p + 2 > n) or not (src[p + 2] in [':', '=', '!', '<', 'P', '>']) then
              Bad(reeModifier, p + 2);
            { up to the character that ends the head }
            k := p + 2;
            case src[k] of
              '<': if (k < n) and (src[k + 1] in ['=', '!']) then Inc(k)
                   else
                   begin
                     while (k <= n) and (src[k] <> '>') do Inc(k);
                     t := t + '(?P' + Copy(src, p + 2, k - p - 1);
                     p := k + 1; k := 0;
                   end;
              'P': begin
                     while (k <= n) and not (src[k] in ['>', ')']) do Inc(k);
                     if (k <= n) and (src[k] = ')') then
                     begin
                       t := t + Copy(src, p, k - p + 1); p := k + 1; atom := True;
                       Continue;
                     end;
                   end;
            end;
            if k > 0 then begin t := t + Copy(src, p, k - p + 1); p := k + 1; end;
          end
          else begin t := t + '('; Inc(p); end;
          Inc(depth);
          if depth >= Length(lev) then SetLength(lev, depth + 8);
          lev[depth].was := lev[depth - 1].now;
          lev[depth].now := lev[depth - 1].now;
          lev[depth].wrapped := 0;
          atom := False;
        end;
      ')':
        begin
          if depth = 0 then Bad(reeUnmatchedClose, p - 1);
          t := t + StringOfChar(')', lev[depth].wrapped) + ')';
          Dec(depth); Inc(p);
          atom := True;
        end;
      '|':
        begin
          t := t + StringOfChar(')', lev[depth].wrapped) + '|';
          if lev[depth].wrapped > 0 then
          begin
            t := t + ModText(lev[depth].now);
            lev[depth].wrapped := 1;
          end;
          Inc(p);
          atom := False;
        end;
      '^': begin
             if lev[depth].now.M then t := t + '(?m:^)' else t := t + '\A';
             Inc(p); atom := False;
           end;
      '$': begin
             if lev[depth].now.M then t := t + '(?m:$)' else t := t + '\Z';
             Inc(p); atom := False;
           end;
      '*', '+', '?', '{':
        begin
          if not atom then Bad(reeNothing, p);
          if c = '{' then
          begin
            k := p + 1; q := 0;
            while (k <= n) and (src[k] in ['0'..'9']) do Inc(k);
            if k = p + 1 then Bad(reeBraces, p);
            q := StrToIntDef(Copy(src, p + 1, k - p - 1), 0);
            if (k <= n) and (src[k] = ',') then
            begin
              Inc(k);
              if (k <= n) and (src[k] in ['0'..'9']) then
              begin
                on1 := False;
                p := k;
                while (k <= n) and (src[k] in ['0'..'9']) do Inc(k);
                if StrToIntDef(Copy(src, p, k - p), MaxInt) < q then Bad(reeMinMax, k - 1);
                t := t + '{' + IntToStr(q) + ',' + Copy(src, p, k - p) + '}';
              end
              else t := t + '{' + IntToStr(q) + ',}';
            end
            else t := t + '{' + IntToStr(q) + '}';
            if (k > n) or (src[k] <> '}') then Bad(reeBraces, n);
            p := k + 1;
          end
          else begin t := t + c; Inc(p); end;
          if (p <= n) and (src[p] = '?') then begin t := t + '?'; Inc(p); end
          else if not lev[depth].now.G then t := t + '?';
          if (p <= n) and (src[p] in ['*', '+', '?', '{']) then Bad(reeNested, p - 1);
          atom := False;
        end;
    else
      if c in ['#', ' ', #9, #10, #13] then t := t + '\';   { X of the engine }
      t := t + c;
      Inc(p);
      atom := True;
    end;
  end;
  if depth > 0 then Bad(reeUnmatched, n);
  Result := t + StringOfChar(')', lev[0].wrapped);
end;

procedure TRegExpr.Compile;
var flags: Integer; t: RegExprString;
begin
  if FCompiled then Exit;
  FErrorPos := 0;
  if FExpr = '' then Error(reeNoExpr);
  t := Translate;
  flags := RE_BYTES or RE_ASCII;
  if FMods.I then flags := flags or RE_IGNORECASE;
  if FMods.S then flags := flags or RE_DOTALL;
  if FMods.X then flags := flags or RE_VERBOSE;
  FRe := ReCompile(t, flags);
  if not FRe.ok then
  begin
    FErrorPos := FRe.errorPos + 1;
    Error(reeOther);
  end;
  FCompiled := True;
end;

{ ------------------------------------------------------------------ matching --- }

function TRegExpr.Search(from: Integer; once: Boolean): Boolean;
var how: Integer;
begin
  Compile;
  FHaveExec := True;
  if from < 1 then Error(reeBadOffset);
  if from > Length(FInput) + 1 then
  begin
    FMatch.matched := False;
    Exit(False);
  end;
  how := RE_SEARCH;
  if once then how := RE_ANCHOR;
  FMatch := ReExec(FRe, FInput, from, Length(FInput) + 1, how, 0);
  Result := FMatch.matched;
end;

function TRegExpr.Exec(const AInputString: RegExprString): Boolean;
begin
  InputString := AInputString;
  Result := Search(1, False);
end;

function TRegExpr.Exec: Boolean;
begin
  Result := Search(1, False);
end;

function TRegExpr.Exec(AOffset: Integer): Boolean;
begin
  Result := Search(AOffset, False);
end;

function TRegExpr.ExecPos(AOffset: Integer): Boolean;
begin
  Result := Search(AOffset, False);
end;

function TRegExpr.ExecPos(AOffset: Integer; ATryOnce: Boolean): Boolean;
begin
  Result := Search(AOffset, ATryOnce);
end;

function TRegExpr.ExecNext: Boolean;
var from: Integer;
begin
  if not FHaveExec then Error(reeNoExec);
  if not FMatch.matched then Exit(False);
  from := FMatch.stops[0];
  if from = FMatch.starts[0] then Inc(from);
  Result := Search(from, False);
end;

function TRegExpr.GetCount: Integer;
begin
  if FMatch.matched then Result := FMatch.count - 1 else Result := -1;
end;

function TRegExpr.GetPos0(i: Integer): Integer;
begin
  Result := -1;
  if FMatch.matched and (i >= 0) and (i < FMatch.count) and (FMatch.starts[i] > 0) then
    Result := FMatch.starts[i];
end;

function TRegExpr.GetLen(i: Integer): Integer;
begin
  Result := -1;
  if GetPos0(i) > 0 then Result := FMatch.stops[i] - FMatch.starts[i];
end;

function TRegExpr.GetMatch(i: Integer): RegExprString;
begin
  Result := '';
  if GetPos0(i) > 0 then
    Result := Copy(FInput, FMatch.starts[i], FMatch.stops[i] - FMatch.starts[i]);
end;

{ --------------------------------------------------------- replace and split --- }

function TRegExpr.Substitute(const ATemplate: RegExprString): RegExprString;
type TCase = (cNone, cLowerOne, cUpperOne, cLower, cUpper);
var p, n, g: Integer; c: Char; mode: TCase;

  procedure Add(const s: RegExprString);
  var t: RegExprString;
  begin
    if s = '' then Exit;
    t := s;
    case mode of
      cLowerOne: t[1] := LowerCase(t[1]);
      cUpperOne: t[1] := UpCase(t[1]);
      cLower: t := LowerCase(t);
      cUpper: t := UpperCase(t);
    end;
    mode := cNone;    { for one character or one group, as in fpc }
    Result := Result + t;
  end;

begin
  if not FMatch.matched then Exit('');
  Result := ''; p := 1; n := Length(ATemplate); mode := cNone;
  while p <= n do
  begin
    c := ATemplate[p];
    if (c = '$') and (p < n) and (ATemplate[p + 1] = '&') then
    begin
      Add(Match[0]);
      Inc(p, 2);
    end
    else if (c = '$') and (p < n) and (ATemplate[p + 1] in ['0'..'9']) then
    begin
      g := 0; Inc(p);
      while (p <= n) and (ATemplate[p] in ['0'..'9']) and (g < 100000) do
      begin
        g := g * 10 + Ord(ATemplate[p]) - 48;
        Inc(p);
      end;
      Add(Match[g]);
    end
    else if (c = '$') and (p + 1 < n) and (ATemplate[p + 1] = '{') and
            (ATemplate[p + 2] in ['0'..'9']) then
    begin
      g := 0; Inc(p, 2);
      while (p <= n) and (ATemplate[p] in ['0'..'9']) and (g < 100000) do
      begin
        g := g * 10 + Ord(ATemplate[p]) - 48;
        Inc(p);
      end;
      if (p <= n) and (ATemplate[p] = '}') then Inc(p);
      Add(Match[g]);
    end
    else if (c = '\') and (p < n) then
    begin
      Inc(p);
      case ATemplate[p] of
        'n': Result := Result + FReplaceLineEnd;
        'r': Result := Result + #13;
        't': Result := Result + #9;
        'f': Result := Result + #12;
        'a': Result := Result + #7;
        'e': Result := Result + #27;
        'x':
          begin
            g := 0;
            if (p < n) and (ATemplate[p + 1] = '{') then
            begin
              Inc(p, 2);
              while (p <= n) and (ATemplate[p] in ['0'..'9', 'a'..'f', 'A'..'F']) do
              begin
                g := (g * 16 + StrToInt('$' + ATemplate[p])) and $FF;
                Inc(p);
              end;
              if (p > n) or (ATemplate[p] <> '}') then begin FErrorPos := p; Error(reeBraces); end;
            end
            else
            begin
              g := StrToIntDef('$' + Copy(ATemplate, p + 1, 2), 0);
              Inc(p, 2);
            end;
            Result := Result + Chr(g);
          end;
        'l': mode := cLowerOne;
        'u': mode := cUpperOne;
        'L': mode := cLower;
        'U': mode := cUpper;
      else Result := Result + ATemplate[p];
      end;
      Inc(p);
    end
    else begin Add(c); Inc(p); end;
  end;
end;

procedure TRegExpr.Split(const AInputStr: RegExprString; APieces: TStrings);
var last: Integer;
begin
  last := 1;
  if Exec(AInputStr) then
    repeat
      APieces.Add(Copy(AInputStr, last, MatchPos[0] - last));
      last := MatchPos[0] + MatchLen[0];
    until not ExecNext;
  APieces.Add(Copy(AInputStr, last, MaxInt));
end;

function TRegExpr.Replace(const AInputStr, AReplaceStr: RegExprString;
                          AUseSubstitution: Boolean): RegExprString;
var last: Integer; t: TReText; s: RegExprString;
begin
  t.s := ''; t.n := 0; last := 1;
  if Exec(AInputStr) then
    repeat
      ReTextAdd(t, AInputStr, last, MatchPos[0] - last);
      if AUseSubstitution then s := Substitute(AReplaceStr) else s := AReplaceStr;
      ReTextAdd(t, s, 1, Length(s));
      last := MatchPos[0] + MatchLen[0];
    until not ExecNext;
  ReTextAdd(t, AInputStr, last, Length(AInputStr) - last + 1);
  Result := ReTextDone(t);
end;

function TRegExpr.ReplaceEx(const AInputStr: RegExprString;
                            AReplaceFunc: TRegExprReplaceFunction): RegExprString;
var last: Integer; t: TReText; s: RegExprString;
begin
  t.s := ''; t.n := 0; last := 1;
  if Exec(AInputStr) then
    repeat
      ReTextAdd(t, AInputStr, last, MatchPos[0] - last);
      s := AReplaceFunc(Self);
      ReTextAdd(t, s, 1, Length(s));
      last := MatchPos[0] + MatchLen[0];
    until not ExecNext;
  ReTextAdd(t, AInputStr, last, Length(AInputStr) - last + 1);
  Result := ReTextDone(t);
end;

function TRegExpr.Replace(const AInputStr: RegExprString;
                          AReplaceFunc: TRegExprReplaceFunction): RegExprString;
begin
  Result := ReplaceEx(AInputStr, AReplaceFunc);
end;

{ ------------------------------------------------------------ the one-liners --- }

function ExecRegExpr(const ARegExpr, AInputStr: RegExprString): Boolean;
var r: TRegExpr;
begin
  r := TRegExpr.Create(ARegExpr);
  try
    Result := r.Exec(AInputStr);
  finally
    r.Free;
  end;
end;

procedure SplitRegExpr(const ARegExpr, AInputStr: RegExprString; APieces: TStrings);
var r: TRegExpr;
begin
  APieces.Clear;
  r := TRegExpr.Create(ARegExpr);
  try
    r.Split(AInputStr, APieces);
  finally
    r.Free;
  end;
end;

function ReplaceRegExpr(const ARegExpr, AInputStr, AReplaceStr: RegExprString;
                        AUseSubstitution: Boolean): RegExprString;
var r: TRegExpr;
begin
  r := TRegExpr.Create(ARegExpr);
  try
    Result := r.Replace(AInputStr, AReplaceStr, AUseSubstitution);
  finally
    r.Free;
  end;
end;

function ReplaceRegExpr(const ARegExpr, AInputStr, AReplaceStr: RegExprString;
                        Options: TRegexReplaceOptions): RegExprString;
var r: TRegExpr;
begin
  r := TRegExpr.Create(ARegExpr);
  try
    r.ModifierI := rroModifierI in Options;
    r.ModifierR := rroModifierR in Options;
    r.ModifierS := rroModifierS in Options;
    r.ModifierG := rroModifierG in Options;
    r.ModifierM := rroModifierM in Options;
    r.ModifierX := rroModifierX in Options;
    r.UseOsLineEndOnReplace := rroUseOsLineEnd in Options;
    Result := r.Replace(AInputStr, AReplaceStr, rroUseSubstitution in Options);
  finally
    r.Free;
  end;
end;

function QuoteRegExprMetaChars(const AStr: RegExprString): RegExprString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(AStr) do
  begin
    if AStr[i] in ['^', '$', '.', '[', '(', ')', '|', '?', '+', '*', '\', '{', ']', '}'] then
      Result := Result + '\';
    Result := Result + AStr[i];
  end;
end;

end.
