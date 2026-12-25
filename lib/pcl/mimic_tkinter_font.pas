unit mimic_tkinter_font;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ `import tkinter.font as tkfont` -- Tk's fonts.
  A Font is a NAMED Tk font, as in CPython: `font=` of a widget takes its name,
  and configure() redraws every widget that uses it. The name goes when the
  object does; Tk itself keeps a font as long as a widget draws with it. }

interface

uses tk, pylib;

{$ifdef PXX_PYKW}

const
  NORMAL = 'normal';
  ROMAN = 'roman';
  BOLD = 'bold';
  ITALIC = 'italic';

type
  TTkFontEval = function(const cmd: AnsiString): AnsiString;

  Font = class
  private
    fOwned: Boolean;               { ours to delete }
  public
    name: AnsiString;
    { Font(family=, size=, weight=, slant=, underline=, overstrike=), or
      Font(font=<name, description or tuple>); exists=True takes the font of
      that name as it is. `root` is accepted: there is one interpreter. }
    constructor Create(const root: Variant = 0; const font: Variant = 0;
                       const name: Variant = 0; const exists: Variant = 0; const pykw: TPyDict = nil);
    destructor Destroy; override;
    { without an argument every value; with one the pixel count }
    function metrics(const what: AnsiString = ''; const displayof: Variant = 0): Variant;
    { the width in pixels `text` takes in this font }
    function measure(const text: Variant; const displayof: Variant = 0): Integer;
    { what Tk made of the description }
    function actual(const option: Variant = 0; const displayof: Variant = 0): Variant;
    function cget(const option: AnsiString): Variant;
    function configure(const pykw: TPyDict = nil): Variant;
    function config(const pykw: TPyDict = nil): Variant;
    function copy: Font;
    function __getitem__(const option: Variant): Variant;
    procedure __setitem__(const option, v: Variant);
    function __str__: AnsiString;
    function __eq__(const other: Variant): Boolean;
  end;

{ every family Tk knows, a tuple of names }
function families(const root: Variant = 0; const displayof: Variant = 0): TPyList;
{ the named fonts there are }
function names(const root: Variant = 0): TPyList;
function nametofont(const name: AnsiString; const root: Variant = 0): Font;

{ A font option's Tk words from a Font, a spec string or a (family, size,
  style...) tuple: each string element braced, so a family with a space stays
  one word. }
function TkFontSpecOf(const f: Variant): AnsiString;

var
  { tkinter's own, which starts Tk and raises TclError }
  TkFontEval: TTkFontEval = nil;

implementation

var
  gFontSeq: Integer = 0;

function FontTcl(const cmd: AnsiString): AnsiString;
begin
  if TkFontEval <> nil then Result := TkFontEval(cmd) else Result := TkEval(cmd);
end;

function TkFontSpecOf(const f: Variant): AnsiString;
var l: TPyList; i: Integer; el: Variant;
begin
  Result := '';
  case pyvartag(f) of
    5, 6: Result := pystr_of(f);
    7:
      begin
        if TObject(pyvarobj(f)) is Font then
        begin
          Result := Font(pyvarobj(f)).name;
          Exit;
        end;
        if not (TObject(pyvarobj(f)) is TPyList) then Exit;
        l := TPyList(pyvarobj(f));
        for i := 0 to l.count - 1 do
        begin
          if i > 0 then Result := Result + ' ';
          el := l.at(i);
          Result := Result + TkQuote(pystr_of(el));
        end;
      end;
  end;
end;

function FontValue(const s: AnsiString): Variant;
{ a whole number is an int, anything else text }
var i: Integer;
begin
  Result := s;
  if (s = '') or (s = '-') then Exit;
  for i := 1 to Length(s) do
    if not (s[i] in ['0'..'9']) and not ((i = 1) and (s[i] = '-')) then Exit;
  Result := pystr_to_int(s);
end;

function FontList(const cmd: AnsiString; tuple: Boolean): TPyList;
var raw, one: AnsiString; i, start: Integer;
begin
  Result := TPyList.Create;
  if tuple then Result.FKind := PYSEQ_TUPLE;
  raw := FontTcl('join [' + cmd + '] "\n"');
  if raw = '' then Exit;
  start := 1;
  for i := 1 to Length(raw) + 1 do
    if (i > Length(raw)) or (raw[i] = #10) then
    begin
      one := System.Copy(raw, start, i - start);
      Result.append(one);
      start := i + 1;
    end;
end;

function FontPairs(const cmd: AnsiString): Variant;
var l: TPyList; d: TPyDict; i: Integer; k: AnsiString;
begin
  d := TPyDict.Create;
  l := FontList(cmd, False);
  i := 0;
  while i + 1 < l.count do
  begin
    k := pystr_of(l.at(i));
    d.setitem(System.Copy(k, 2, Length(k) - 1), FontValue(pystr_of(l.at(i + 1))));
    i := i + 2;
  end;
  PXXObjRelease(Pointer(l));
  begin Result := d; PXXObjRelease(Pointer(d)); end;
end;

function FontOpts(kw: TPyDict): AnsiString;
var ks: TPyList; i: Integer; v: Variant; w: AnsiString;
begin
  Result := '';
  if kw = nil then Exit;
  ks := kw.keylist;
  for i := 0 to ks.count - 1 do
  begin
    v := kw.get(ks.at(i));
    if pyvartag(v) = 0 then Continue;
    if pyvartag(v) = 4 then
    begin
      if pyvar_to_int(v) <> 0 then w := '1' else w := '0';
    end
    else w := pystr_of(v);
    Result := Result + ' -' + pystr_of(ks.at(i)) + ' ' + TkQuote(w);
  end;
  PXXObjRelease(Pointer(ks));
end;

function FontKnown(const n: AnsiString): Boolean;
begin
  Result := FontTcl('expr {[lsearch -exact [font names] ' + TkQuote(n) + '] >= 0}') = '1';
end;

constructor Font.Create(const root: Variant; const font: Variant;
                        const name: Variant; const exists: Variant; const pykw: TPyDict);
var spec: AnsiString; had: Boolean;
begin
  fOwned := False;
  spec := TkFontSpecOf(font);
  if spec <> '' then spec := FontTcl('font actual ' + TkQuote(spec))
  else spec := FontOpts(pykw);
  if pyvartag(name) in [5, 6] then Self.name := pystr_of(name)
  else
  begin
    Inc(gFontSeq);
    Self.name := 'font' + pystr_of(gFontSeq);
  end;
  had := (pyvartag(exists) <> 0) and pyvar_to_bool(exists);
  if had then
  begin
    if not FontKnown(Self.name) then
      FontTcl('error ' + TkQuote('named font ' + Self.name + ' does not already exist'));
    if spec <> '' then FontTcl('font configure ' + TkQuote(Self.name) + ' ' + spec);
  end
  else
  begin
    FontTcl('font create ' + TkQuote(Self.name) + ' ' + spec);
    fOwned := True;
  end;
end;

destructor Font.Destroy;
begin
  { the plain TkEval: Tk may be gone, and nothing may raise here }
  if fOwned and (name <> '') then TkEval('catch {font delete ' + TkQuote(name) + '}');
  inherited Destroy;
end;

function FontWhere(const displayof: Variant): AnsiString;
begin
  { there is one display }
  if (pyvartag(displayof) = 7) then Result := ' -displayof .' else Result := '';
end;

function Font.metrics(const what: AnsiString; const displayof: Variant): Variant;
begin
  if what = '' then
    Result := FontPairs('font metrics ' + TkQuote(name) + FontWhere(displayof))
  else
    Result := FontValue(FontTcl('font metrics ' + TkQuote(name) + FontWhere(displayof) + ' -' + what));
end;

function Font.measure(const text: Variant; const displayof: Variant): Integer;
begin
  Result := pystr_to_int(FontTcl('font measure ' + TkQuote(name) + FontWhere(displayof) + ' ' + TkQuote(pystr_of(text))));
end;

function Font.actual(const option: Variant; const displayof: Variant): Variant;
begin
  if pyvartag(option) in [5, 6] then
    Result := FontValue(FontTcl('font actual ' + TkQuote(name) + FontWhere(displayof) + ' -' + pystr_of(option)))
  else
    Result := FontPairs('font actual ' + TkQuote(name) + FontWhere(displayof));
end;

function Font.cget(const option: AnsiString): Variant;
begin
  Result := FontValue(FontTcl('font configure ' + TkQuote(name) + ' -' + option));
end;

function Font.configure(const pykw: TPyDict): Variant;
begin
  if (pykw = nil) or (pykw.count = 0) then
    Result := FontPairs('font configure ' + TkQuote(name))
  else
  begin
    FontTcl('font configure ' + TkQuote(name) + FontOpts(pykw));
    Result := pynone;
  end;
end;

function Font.config(const pykw: TPyDict): Variant;
begin
  Result := configure(pykw);
end;

function Font.copy: Font;
begin
  Result := Font.Create(0, Self.name);
end;

function Font.__getitem__(const option: Variant): Variant;
begin
  Result := cget(pystr_of(option));
end;

procedure Font.__setitem__(const option, v: Variant);
var d: TPyDict;
begin
  d := TPyDict.Create;
  d.setitem(option, v);
  FontTcl('font configure ' + TkQuote(name) + FontOpts(d));
  PXXObjRelease(Pointer(d));
end;

function Font.__str__: AnsiString;
begin
  Result := name;
end;

function Font.__eq__(const other: Variant): Boolean;
begin
  Result := (pyvartag(other) = 7) and (TObject(pyvarobj(other)) is Font) and
            (Font(pyvarobj(other)).name = name);
end;

function families(const root: Variant; const displayof: Variant): TPyList;
begin
  Result := FontList('font families' + FontWhere(displayof), True);
end;

function names(const root: Variant): TPyList;
begin
  Result := FontList('font names', True);
end;

function nametofont(const name: AnsiString; const root: Variant): Font;
begin
  Result := Font.Create(root, 0, name, True);
end;


{$else}
{$I mimic_tkinter_font_pin.inc}
{$endif}
end.
