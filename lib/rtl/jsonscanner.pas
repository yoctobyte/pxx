{ SPDX-License-Identifier: Zlib }
unit jsonscanner;
{ JSON text to tokens, FPC's unit. feature-p-json-units }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes;

resourcestring
  SErrInvalidCharacter = 'Invalid character at line %d, pos %d: ''%s''';
  SUnterminatedComment = 'Unterminated comment at line %d, pos %d: ''%s''';
  SErrOpenString = 'string exceeds end of line %d';

type
  TJSONToken = (tkEOF, tkWhitespace, tkString, tkNumber, tkTrue, tkFalse, tkNull, tkComma, tkColon, tkCurlyBraceOpen,
    tkCurlyBraceClose, tkSquaredBraceOpen, tkSquaredBraceClose, tkIdentifier, tkComment, tkUnknown);
  EScannerError = class(EParserError);
  TJSONOption = (joUTF8, joStrict, joComments, joIgnoreTrailingComma, joIgnoreDuplicates, joBOMCheck);
  TJSONOptions = set of TJSONOption;

const
  DefaultOptions = [joUTF8];

type
  TJSONScanner = class
  private
    FSource: RawByteString;
    FAt: Integer;          { the next character }
    FLineStart: Integer;   { where the line of FAt begins }
    FCurRow: Integer;
    FCurToken: TJSONToken;
    FCurTokenString: string;
    FOptions: TJSONOptions;
    function GetCurColumn: Integer;
    function GetCurLine: string;
    function GetO(AIndex: TJSONOption): Boolean;
    procedure SetO(AIndex: TJSONOption; AValue: Boolean);
    procedure Start(const aSource: RawByteString; AOptions: TJSONOptions);
    function Look(p: Integer): Char;
    procedure BadChar(p: Integer);
    procedure ReadString(q: Char);
    procedure ReadNumber;
    procedure SkipComment;
  protected
    procedure Error(const Msg: string); overload;
    procedure Error(const Msg: string; const Args: array of const); overload;
  public
    constructor Create(Source: TStream; AUseUTF8: Boolean = True); overload;
    constructor Create(Source: TStream; AOptions: TJSONOptions); overload;
    constructor Create(const aSource: RawByteString; AUseUTF8: Boolean = True); overload;
    constructor Create(const aSource: RawByteString; AOptions: TJSONOptions); overload;
    function FetchToken: TJSONToken;
    property CurLine: string read GetCurLine;
    property CurRow: Integer read FCurRow;
    property CurColumn: Integer read GetCurColumn;
    property CurToken: TJSONToken read FCurToken;
    property CurTokenString: string read FCurTokenString;
    { strings between " only, member names in quotes }
    property Strict: Boolean index joStrict read GetO write SetO;
    property UseUTF8: Boolean index joUTF8 read GetO write SetO;
    property Options: TJSONOptions read FOptions write FOptions;
  end;

const
  TokenInfos: array[TJSONToken] of string = ('EOF', 'Whitespace', 'String', 'Number', 'True', 'False', 'Null', ',', ':',
    '{', '}', '[', ']', 'identifier', 'comment', '');

implementation

procedure TJSONScanner.Start(const aSource: RawByteString; AOptions: TJSONOptions);
begin
  FSource := aSource;
  FOptions := AOptions;
  FAt := 1;
  if (joBOMCheck in FOptions) and (Copy(FSource, 1, 3) = #$EF#$BB#$BF) then FAt := 4;
  FLineStart := FAt;
  FCurRow := 1;
end;

constructor TJSONScanner.Create(const aSource: RawByteString; AOptions: TJSONOptions);
begin
  inherited Create;
  Start(aSource, AOptions);
end;

constructor TJSONScanner.Create(const aSource: RawByteString; AUseUTF8: Boolean);
begin
  inherited Create;
  if AUseUTF8 then Start(aSource, DefaultOptions) else Start(aSource, DefaultOptions - [joUTF8]);
end;

constructor TJSONScanner.Create(Source: TStream; AOptions: TJSONOptions);
var s: RawByteString; n, got: LongInt;
begin
  inherited Create;
  s := '';
  n := 0;
  { from where the stream stands; it need not know its size }
  repeat
    SetLength(s, n + 4096 + n div 2);
    got := Source.Read(s[n + 1], Length(s) - n);
    if got > 0 then n := n + got;
  until got <= 0;
  SetLength(s, n);
  Start(s, AOptions);
end;

constructor TJSONScanner.Create(Source: TStream; AUseUTF8: Boolean);
begin
  if AUseUTF8 then Create(Source, DefaultOptions) else Create(Source, DefaultOptions - [joUTF8]);
end;

function TJSONScanner.GetO(AIndex: TJSONOption): Boolean;
begin
  Result := AIndex in FOptions;
end;

procedure TJSONScanner.SetO(AIndex: TJSONOption; AValue: Boolean);
begin
  if AValue then Include(FOptions, AIndex) else Exclude(FOptions, AIndex);
end;

function TJSONScanner.Look(p: Integer): Char;
begin
  if p <= Length(FSource) then Result := FSource[p] else Result := #0;
end;

function TJSONScanner.GetCurColumn: Integer;
begin
  if FAt > Length(FSource) + 1 then Result := 0 else Result := FAt - FLineStart;
end;

function TJSONScanner.GetCurLine: string;
var e: Integer;
begin
  e := FLineStart;
  while not (Look(e) in [#0, #10, #13]) do Inc(e);
  Result := Copy(FSource, FLineStart, e - FLineStart);
end;

procedure TJSONScanner.Error(const Msg: string);
begin
  raise EScannerError.Create(Msg);
end;

procedure TJSONScanner.Error(const Msg: string; const Args: array of const);
begin
  raise EScannerError.CreateFmt(Msg, Args);
end;

procedure TJSONScanner.BadChar(p: Integer);
begin
  Error(SErrInvalidCharacter, [FCurRow, p - FLineStart, Look(p)]);
end;

procedure TJSONScanner.ReadString(q: Char);
var s: string; from, v, w: Integer; u: UnicodeString;

  function Hex4(p: Integer): Integer;
  var i: Integer;
  begin
    Result := 0;
    for i := p to p + 3 do
      case Look(i) of
        '0'..'9': Result := Result * 16 + Ord(FSource[i]) - Ord('0');
        'a'..'f': Result := Result * 16 + Ord(FSource[i]) - Ord('a') + 10;
        'A'..'F': Result := Result * 16 + Ord(FSource[i]) - Ord('A') + 10;
      else
        BadChar(i);
      end;
  end;

begin
  s := '';
  Inc(FAt);
  from := FAt;
  while True do
  begin
    if FAt > Length(FSource) then Error(SErrOpenString, [FCurRow]);
    if FSource[FAt] = q then Break;
    if FSource[FAt] <> '\' then
    begin
      if FSource[FAt] = #10 then
      begin
        Inc(FCurRow);
        FLineStart := FAt + 1;
      end;
      Inc(FAt);
      Continue;
    end;
    s := s + Copy(FSource, from, FAt - from);
    Inc(FAt);
    case Look(FAt) of
      '"', '\', '/', '''': s := s + FSource[FAt];
      'b': s := s + #8;
      't': s := s + #9;
      'n': s := s + #10;
      'f': s := s + #12;
      'r': s := s + #13;
      'u':
        begin
          v := Hex4(FAt + 1);
          Inc(FAt, 4);
          u := WideChar(v);
          { a surrogate pair is one character }
          if (v >= $D800) and (v < $DC00) and (Look(FAt + 1) = '\') and (Look(FAt + 2) = 'u') then
          begin
            w := Hex4(FAt + 3);
            if (w >= $DC00) and (w < $E000) then
            begin
              u := u + WideChar(w);
              Inc(FAt, 6);
            end;
          end;
          if joUTF8 in FOptions then s := s + UTF8Encode(u) else s := s + AnsiString(u);
        end;
      #0: Error(SErrOpenString, [FCurRow]);
    else
      BadChar(FAt);
    end;
    Inc(FAt);
    from := FAt;
  end;
  FCurTokenString := s + Copy(FSource, from, FAt - from);
  Inc(FAt);
end;

procedure TJSONScanner.ReadNumber;
var from: Integer;
begin
  from := FAt;
  if Look(FAt) = '-' then Inc(FAt);
  if not (Look(FAt) in ['0'..'9', '.']) then BadChar(FAt);
  while Look(FAt) in ['0'..'9'] do Inc(FAt);
  if Look(FAt) = '.' then
  begin
    if not (Look(FAt + 1) in ['0'..'9']) then BadChar(FAt);
    Inc(FAt);
    while Look(FAt) in ['0'..'9'] do Inc(FAt);
  end;
  if Look(FAt) in ['e', 'E'] then
  begin
    Inc(FAt);
    if Look(FAt) in ['+', '-'] then Inc(FAt);
    if not (Look(FAt) in ['0'..'9']) then BadChar(FAt);
    while Look(FAt) in ['0'..'9'] do Inc(FAt);
  end;
  if not (Look(FAt) in [#0..' ', '}', ']', ',']) then BadChar(FAt);
  FCurTokenString := Copy(FSource, from, FAt - from);
end;

procedure TJSONScanner.SkipComment;
var from: Integer;
begin
  from := FAt;
  if not (joComments in FOptions) or not (Look(FAt + 1) in ['/', '*']) then BadChar(FAt);
  if Look(FAt + 1) = '/' then
  begin
    while not (Look(FAt) in [#0, #10, #13]) do Inc(FAt);
    FCurTokenString := Copy(FSource, from + 2, FAt - from - 2);
    Exit;
  end;
  Inc(FAt, 2);
  while (Look(FAt) <> '*') or (Look(FAt + 1) <> '/') do
  begin
    if FAt > Length(FSource) then Error(SUnterminatedComment, [FCurRow, FAt - FLineStart, '']);
    if FSource[FAt] = #10 then
    begin
      Inc(FCurRow);
      FLineStart := FAt + 1;
    end;
    Inc(FAt);
  end;
  FCurTokenString := Copy(FSource, from + 2, FAt - from - 2);
  Inc(FAt, 2);
end;

function TJSONScanner.FetchToken: TJSONToken;
var from: Integer; w: string;

  procedure One(t: TJSONToken);
  begin
    FetchToken := t;
    Inc(FAt);
  end;

begin
  FCurTokenString := '';
  if FAt > Length(FSource) then
  begin
    FAt := Length(FSource) + 2;
    FCurToken := tkEOF;
    Exit(tkEOF);
  end;
  case FSource[FAt] of
    #0, #9, #10, #13, ' ':
      begin
        Result := tkWhitespace;
        while (FAt <= Length(FSource)) and (FSource[FAt] in [#0, #9, #10, #13, ' ']) do
        begin
          if FSource[FAt] = #10 then
          begin
            Inc(FCurRow);
            FLineStart := FAt + 1;
          end;
          Inc(FAt);
        end;
      end;
    '"': begin ReadString('"'); Result := tkString; end;
    '''':
      begin
        if joStrict in FOptions then BadChar(FAt);
        ReadString('''');
        Result := tkString;
      end;
    '0'..'9', '-', '.': begin ReadNumber; Result := tkNumber; end;
    ',': One(tkComma);
    ':': One(tkColon);
    '{': One(tkCurlyBraceOpen);
    '}': One(tkCurlyBraceClose);
    '[': One(tkSquaredBraceOpen);
    ']': One(tkSquaredBraceClose);
    '/': begin SkipComment; Result := tkComment; end;
    'a'..'z', 'A'..'Z', '_':
      begin
        from := FAt;
        while Look(FAt) in ['a'..'z', 'A'..'Z', '0'..'9', '_'] do Inc(FAt);
        w := Copy(FSource, from, FAt - from);
        FCurTokenString := w;
        if SameText(w, 'true') then Result := tkTrue
        else if SameText(w, 'false') then Result := tkFalse
        else if SameText(w, 'null') then Result := tkNull
        else if joStrict in FOptions then BadChar(from)
        else Result := tkIdentifier;
      end;
  else
    BadChar(FAt);
  end;
  FCurToken := Result;
end;

end.
