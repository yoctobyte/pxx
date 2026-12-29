{ SPDX-License-Identifier: Zlib }
unit URIParser;
{ Taking a URI apart and putting it together (RFC 3986), FPC's unit.
  feature-p-hash-and-uri-units }
{$mode objfpc}{$H+}
interface

type
  TURI = record
    Protocol: string;
    Username: string;
    Password: string;
    Host: string;
    Port: Word;
    Path: string;       { up to and with the last slash }
    Document: string;
    Params: string;
    Bookmark: string;
    HasAuthority: Boolean;
  end;

function EncodeURI(const URI: TURI): string;
function ParseURI(const URI: string; Decode: Boolean = True): TURI; overload;
function ParseURI(const URI, DefaultProtocol: string; DefaultPort: Word; Decode: Boolean = True): TURI; overload;
function ResolveRelativeURI(const BaseUri, RelUri: AnsiString; out ResultUri: AnsiString): Boolean;
function URIToFilename(const URI: string; out Filename: string): Boolean;
function FilenameToURI(const Filename: string; Encode: Boolean = True): string;
function IsAbsoluteURI(const UriReference: string): Boolean;

implementation

uses SysUtils, StrUtils;

const
  Unreserved = ['A'..'Z', 'a'..'z', '0'..'9', '-', '.', '_', '~', '!', '$', '&', '''', '(', ')', '*', '+', ',', ';', '=', ':', '@'];
  InPath = Unreserved + ['/'];
  InQuery = Unreserved + ['/', '?'];

type
  TCharSet = set of Char;

function Escape(const s: string; const ok: TCharSet): string;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(s) do
    if s[i] in ok then Result := Result + s[i] else Result := Result + '%' + HexStr(Ord(s[i]), 2);
end;

function Unescape(const s: string): string;
var i, v: Integer;
begin
  Result := '';
  i := 1;
  while i <= Length(s) do
  begin
    if (s[i] = '%') and (i + 2 <= Length(s)) and TryStrToInt('$' + Copy(s, i + 1, 2), v) then
    begin
      Result := Result + Chr(v);
      Inc(i, 3);
    end
    else
    begin
      Result := Result + s[i];
      Inc(i);
    end;
  end;
end;

function SchemeLength(const s: string): Integer;
{ the characters before the ':' of `scheme:`, 0 when there is none }
var i: Integer;
begin
  Result := 0;
  if (s = '') or not (s[1] in ['A'..'Z', 'a'..'z']) then Exit;
  for i := 2 to Length(s) do
    if s[i] = ':' then Exit(i - 1)
    else if not (s[i] in ['A'..'Z', 'a'..'z', '0'..'9', '+', '-', '.']) then Exit;
end;

function EncodeURI(const URI: TURI): string;
begin
  Result := '';
  if URI.Protocol <> '' then Result := LowerCase(URI.Protocol) + ':';
  if URI.HasAuthority or (URI.Host <> '') then
  begin
    Result := Result + '//';
    if URI.Username <> '' then
    begin
      Result := Result + URI.Username;
      if URI.Password <> '' then Result := Result + ':' + URI.Password;
      Result := Result + '@';
    end;
    Result := Result + URI.Host;
  end;
  if URI.Port <> 0 then Result := Result + ':' + IntToStr(URI.Port);
  Result := Result + Escape(URI.Path, InPath);
  if URI.Document <> '' then
  begin
    if (URI.Path <> '') and (URI.Path[Length(URI.Path)] <> '/') then Result := Result + '/';
    Result := Result + Escape(URI.Document, InPath);
  end;
  if URI.Params <> '' then Result := Result + '?' + Escape(URI.Params, InQuery);
  if URI.Bookmark <> '' then Result := Result + '#' + Escape(URI.Bookmark, InQuery);
end;

function ParseURI(const URI: string; Decode: Boolean): TURI;
begin
  Result := ParseURI(URI, '', 0, Decode);
end;

function ParseURI(const URI, DefaultProtocol: string; DefaultPort: Word; Decode: Boolean): TURI;
var s, auth: string; i, v: Integer;

  function Plain(const t: string): string;
  begin
    if Decode then Result := Unescape(t) else Result := t;
  end;

begin
  Result.Protocol := LowerCase(DefaultProtocol);
  Result.Username := '';
  Result.Password := '';
  Result.Host := '';
  Result.Port := DefaultPort;
  Result.Path := '';
  Result.Document := '';
  Result.Params := '';
  Result.Bookmark := '';
  Result.HasAuthority := False;
  s := URI;
  i := RPos('#', s);
  if i > 0 then
  begin
    Result.Bookmark := Plain(Copy(s, i + 1, Length(s)));
    SetLength(s, i - 1);
  end;
  i := RPos('?', s);
  if i > 0 then
  begin
    Result.Params := Plain(Copy(s, i + 1, Length(s)));
    SetLength(s, i - 1);
  end;
  i := SchemeLength(s);
  if i > 0 then
  begin
    Result.Protocol := Copy(s, 1, i);
    Delete(s, 1, i + 1);
  end;
  if Copy(s, 1, 2) = '//' then
  begin
    Result.HasAuthority := True;
    Delete(s, 1, 2);
    i := Pos('/', s);
    if i = 0 then i := Length(s) + 1;
    auth := Copy(s, 1, i - 1);
    Delete(s, 1, i - 1);
    i := Pos('@', auth);
    if i > 0 then
    begin
      Result.Username := Copy(auth, 1, i - 1);
      Delete(auth, 1, i);
      i := Pos(':', Result.Username);
      if i > 0 then
      begin
        Result.Password := Copy(Result.Username, i + 1, Length(Result.Username));
        SetLength(Result.Username, i - 1);
      end;
    end;
    i := RPos(':', auth);
    if (i > 0) and (i < Length(auth)) and (auth[i + 1] in ['0'..'9']) and TryStrToInt(Copy(auth, i + 1, Length(auth)), v) then
    begin
      Result.Port := v;
      SetLength(auth, i - 1);
    end;
    Result.Host := auth;
  end;
  { a ':' in the last part keeps it in the path, as in FPC }
  i := Length(s);
  while (i > 0) and not (s[i] in ['/', ':']) do Dec(i);
  if (i > 0) and (s[i] = ':') then i := Length(s);
  auth := Copy(s, i + 1, Length(s));
  if (auth = '.') or (auth = '..') then i := Length(s);
  Result.Path := Plain(Copy(s, 1, i));
  Result.Document := Plain(Copy(s, i + 1, Length(s)));
end;

function WithoutDots(const p: string): string;
{ RFC 3986 5.2.4: `.` and `..` taken out of a path }
var i, k: Integer; seg: string;
begin
  Result := '';
  i := 1;
  while i <= Length(p) do
  begin
    k := i;
    while (k <= Length(p)) and (p[k] <> '/') do Inc(k);
    seg := Copy(p, i, k - i + 1);   { with its slash }
    if (seg = '..') or (seg = '../') then
    begin
      if Length(Result) > 1 then
      begin
        SetLength(Result, Length(Result) - 1);
        while (Result <> '') and (Result[Length(Result)] <> '/') do SetLength(Result, Length(Result) - 1);
      end;
    end
    else if (seg <> '.') and (seg <> './') then Result := Result + seg;
    i := k + 1;
  end;
end;

function ResolveRelativeURI(const BaseUri, RelUri: AnsiString; out ResultUri: AnsiString): Boolean;
var b, r: TURI;
begin
  ResultUri := '';
  b := ParseURI(BaseUri);
  r := ParseURI(RelUri);
  Result := (b.Protocol <> '') or (r.Protocol <> '');
  if not Result then Exit;
  if r.Protocol <> '' then
  begin
    r.Path := WithoutDots(r.Path);
    ResultUri := EncodeURI(r);
    Exit;
  end;
  r.Protocol := b.Protocol;
  if not r.HasAuthority then
  begin
    r.HasAuthority := b.HasAuthority;
    r.Username := b.Username;
    r.Password := b.Password;
    r.Host := b.Host;
    r.Port := b.Port;
    if (r.Path = '') and (r.Document = '') then
    begin
      r.Path := b.Path;
      r.Document := b.Document;
      if r.Params = '' then r.Params := b.Params;
    end
    else if Copy(r.Path, 1, 1) <> '/' then
      if (b.Path = '') and b.HasAuthority then r.Path := '/' + r.Path
      else r.Path := b.Path + r.Path;
  end;
  r.Path := WithoutDots(r.Path);
  ResultUri := EncodeURI(r);
end;

function URIToFilename(const URI: string; out Filename: string): Boolean;
var u: TURI;
begin
  u := ParseURI(URI);
  Result := (u.Protocol = '') or SameText(u.Protocol, 'file');
  if Result then Filename := u.Path + u.Document else Filename := '';
end;

function FilenameToURI(const Filename: string; Encode: Boolean): string;
begin
  if Copy(Filename, 1, 1) = '/' then Result := 'file://'
  else if (Length(Filename) > 2) and (Filename[2] = ':') then Result := 'file:///'
  else Result := 'file:';
  if Encode then Result := Result + Escape(Filename, InPath) else Result := Result + Filename;
end;

function IsAbsoluteURI(const UriReference: string): Boolean;
begin
  Result := SchemeLength(UriReference) > 0;
end;

end.
