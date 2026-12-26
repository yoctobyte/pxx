{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxcurses;
{$MODE PXX}
{ The system's ncurses for lib/rtl/mimic_curses.py: its functions as they are,
  a window being a number, and below them those that need C's structures. }

interface

uses pylib;

type
  { a window of our own: deleted with its object }
  TCuWin = class
  public
    H: NativeInt;
    constructor Create(handle: NativeInt);
    destructor Destroy; override;
  end;

function initscr: NativeInt; cdecl; external 'libncursesw.so.6';
function endwin: Integer; cdecl; external 'libncursesw.so.6';
function beep: Integer; cdecl; external 'libncursesw.so.6';
function flash: Integer; cdecl; external 'libncursesw.so.6';
function flushinp: Integer; cdecl; external 'libncursesw.so.6';
function doupdate: Integer; cdecl; external 'libncursesw.so.6';
function cbreak: Integer; cdecl; external 'libncursesw.so.6';
function nocbreak: Integer; cdecl; external 'libncursesw.so.6';
function echo: Integer; cdecl; external 'libncursesw.so.6';
function noecho: Integer; cdecl; external 'libncursesw.so.6';
function nl: Integer; cdecl; external 'libncursesw.so.6';
function nonl: Integer; cdecl; external 'libncursesw.so.6';
function raw: Integer; cdecl; external 'libncursesw.so.6';
function noraw: Integer; cdecl; external 'libncursesw.so.6';
function savetty: Integer; cdecl; external 'libncursesw.so.6';
function resetty: Integer; cdecl; external 'libncursesw.so.6';
function def_prog_mode: Integer; cdecl; external 'libncursesw.so.6';
function def_shell_mode: Integer; cdecl; external 'libncursesw.so.6';
function reset_prog_mode: Integer; cdecl; external 'libncursesw.so.6';
function reset_shell_mode: Integer; cdecl; external 'libncursesw.so.6';
function start_color: Integer; cdecl; external 'libncursesw.so.6';
function use_default_colors: Integer; cdecl; external 'libncursesw.so.6';
function baudrate: Integer; cdecl; external 'libncursesw.so.6';
function halfdelay(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function curs_set(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function delay_output(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function napms(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function typeahead(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function mouseinterval(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function ungetch(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function unget_wch(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function resizeterm(a: Integer; b: Integer): Integer; cdecl; external 'libncursesw.so.6';
function resize_term(a: Integer; b: Integer): Integer; cdecl; external 'libncursesw.so.6';
function assume_default_colors(a: Integer; b: Integer): Integer; cdecl; external 'libncursesw.so.6';
function set_escdelay(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function get_escdelay: Integer; cdecl; external 'libncursesw.so.6';
procedure noqiflush; cdecl; external 'libncursesw.so.6';
procedure qiflush; cdecl; external 'libncursesw.so.6';
procedure filter; cdecl; external 'libncursesw.so.6';
procedure use_env(a: Boolean); cdecl; external 'libncursesw.so.6';
function intrflush(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
function meta(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
function has_colors: Boolean; cdecl; external 'libncursesw.so.6';
function can_change_color: Boolean; cdecl; external 'libncursesw.so.6';
function has_ic: Boolean; cdecl; external 'libncursesw.so.6';
function has_il: Boolean; cdecl; external 'libncursesw.so.6';
function isendwin: Boolean; cdecl; external 'libncursesw.so.6';
function is_term_resized(a: Integer; b: Integer): Boolean; cdecl; external 'libncursesw.so.6';
function erasechar: Integer; cdecl; external 'libncursesw.so.6';
function killchar: Integer; cdecl; external 'libncursesw.so.6';
function has_key(a: Integer): Integer; cdecl; external 'libncursesw.so.6';
function init_extended_pair(a: Integer; b: Integer; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function init_extended_color(a: Integer; b: Integer; c: Integer; d: Integer): Integer; cdecl; external 'libncursesw.so.6';
function termattrs: LongWord; cdecl; external 'libncursesw.so.6';
function newwin(a: Integer; b: Integer; c: Integer; d: Integer): NativeInt; cdecl; external 'libncursesw.so.6';
function newpad(a: Integer; b: Integer): NativeInt; cdecl; external 'libncursesw.so.6';
function subwin(a: NativeInt; b: Integer; c: Integer; d: Integer; e: Integer): NativeInt; cdecl; external 'libncursesw.so.6';
function derwin(a: NativeInt; b: Integer; c: Integer; d: Integer; e: Integer): NativeInt; cdecl; external 'libncursesw.so.6';
function subpad(a: NativeInt; b: Integer; c: Integer; d: Integer; e: Integer): NativeInt; cdecl; external 'libncursesw.so.6';
function delwin(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function is_pad(a: NativeInt): Boolean; cdecl; external 'libncursesw.so.6';
function wrefresh(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wnoutrefresh(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function prefresh(a: NativeInt; b: Integer; c: Integer; d: Integer; e: Integer; f: Integer; g: Integer): Integer; cdecl; external 'libncursesw.so.6';
function pnoutrefresh(a: NativeInt; b: Integer; c: Integer; d: Integer; e: Integer; f: Integer; g: Integer): Integer; cdecl; external 'libncursesw.so.6';
function werase(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wclear(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wclrtobot(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wclrtoeol(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wdelch(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function winsdelln(a: NativeInt; b: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wmove(a: NativeInt; b: Integer; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wscrl(a: NativeInt; b: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wsetscrreg(a: NativeInt; b: Integer; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wresize(a: NativeInt; b: Integer; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function mvwin(a: NativeInt; b: Integer; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function mvderwin(a: NativeInt; b: Integer; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function keypad(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
function nodelay(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
function notimeout(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
function leaveok(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
function scrollok(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
function clearok(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
function idlok(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
procedure idcok(a: NativeInt; b: Boolean); cdecl; external 'libncursesw.so.6';
procedure immedok(a: NativeInt; b: Boolean); cdecl; external 'libncursesw.so.6';
function syncok(a: NativeInt; b: Boolean): Integer; cdecl; external 'libncursesw.so.6';
procedure wtimeout(a: NativeInt; b: Integer); cdecl; external 'libncursesw.so.6';
procedure wsyncup(a: NativeInt); cdecl; external 'libncursesw.so.6';
procedure wsyncdown(a: NativeInt); cdecl; external 'libncursesw.so.6';
procedure wcursyncup(a: NativeInt); cdecl; external 'libncursesw.so.6';
function wredrawln(a: NativeInt; b: Integer; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function redrawwin(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function touchwin(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function untouchwin(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wtouchln(a: NativeInt; b: Integer; c: Integer; d: Integer): Integer; cdecl; external 'libncursesw.so.6';
function is_linetouched(a: NativeInt; b: Integer): Boolean; cdecl; external 'libncursesw.so.6';
function is_wintouched(a: NativeInt): Boolean; cdecl; external 'libncursesw.so.6';
function wattrset(a: NativeInt; b: LongWord): Integer; cdecl; external 'libncursesw.so.6';
function getattrs(a: NativeInt): LongWord; cdecl; external 'libncursesw.so.6';
function wattr_on(a: NativeInt; b: LongWord; c: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wattr_off(a: NativeInt; b: LongWord; c: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wchgat(a: NativeInt; b: Integer; c: LongWord; d: SmallInt; e: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function waddch(a: NativeInt; b: LongWord): Integer; cdecl; external 'libncursesw.so.6';
function wechochar(a: NativeInt; b: LongWord): Integer; cdecl; external 'libncursesw.so.6';
function winsch(a: NativeInt; b: LongWord): Integer; cdecl; external 'libncursesw.so.6';
function winch(a: NativeInt): LongWord; cdecl; external 'libncursesw.so.6';
function getbkgd(a: NativeInt): LongWord; cdecl; external 'libncursesw.so.6';
function wbkgd(a: NativeInt; b: LongWord): Integer; cdecl; external 'libncursesw.so.6';
procedure wbkgdset(a: NativeInt; b: LongWord); cdecl; external 'libncursesw.so.6';
function wborder(a: NativeInt; b: LongWord; c: LongWord; d: LongWord; e: LongWord; f: LongWord; g: LongWord; h: LongWord; i: LongWord): Integer; cdecl; external 'libncursesw.so.6';
function whline(a: NativeInt; b: LongWord; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wvline(a: NativeInt; b: LongWord; c: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wgetch(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function getcury(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function getcurx(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function getmaxy(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function getmaxx(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function getbegy(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function getbegx(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function getpary(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function getparx(a: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function wenclose(a: NativeInt; b: Integer; c: Integer): Boolean; cdecl; external 'libncursesw.so.6';
function overwrite(a: NativeInt; b: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function overlay(a: NativeInt; b: NativeInt): Integer; cdecl; external 'libncursesw.so.6';
function copywin(a: NativeInt; b: NativeInt; c: Integer; d: Integer; e: Integer; f: Integer; g: Integer; h: Integer; i: Integer): Integer; cdecl; external 'libncursesw.so.6';

function cu_own(handle: NativeInt): TCuWin;
{ wide output follows the locale of the environment }
{ in C's environment; None takes it away }
procedure cu_setenv(const name: AnsiString; const value: Variant);
procedure cu_locale;
{ 0, or what setupterm said: 1 hardcopy, 2 not found, 3 no database }
function cu_setupterm(const term: Variant; fd: Integer): Integer;
{ COLORS, COLOR_PAIRS, LINES, COLS; the character of a line drawing }
function cu_number(const name: AnsiString): Integer;
function cu_acs(c: Integer): LongWord;

{ ---- one character, whatever plane it is on; attr with its colour pair }
function cu_put(what: Integer; w: NativeInt; code: Integer; attr: LongWord; n: Integer): Integer;
function cu_border(w: NativeInt; codes: TPyList): Integer;
{ at most n characters of text, n < 0 all of it }
function cu_addstr(w: NativeInt; const text: AnsiString; n: Integer): Integer;
function cu_insstr(w: NativeInt; const text: AnsiString; n: Integer): Integer;
function cu_instr(w: NativeInt; n: Integer): TPyBytes;
{ None, or what was typed until the line's end }
function cu_getstr(w: NativeInt; n: Integer): Variant;
{ [kind, value]: 0 a character, 1 a key, -1 nothing }
function cu_get_wch(w: NativeInt): TPyList;
{ wait for a key; False when a signal came }
function cu_wait(ms: Integer): Boolean;

function cu_unctrl(c: LongWord): TPyBytes;
function cu_keyname(c: Integer): Variant;
function cu_longname: TPyBytes;
function cu_termname: TPyBytes;
function cu_tigetstr(const cap: AnsiString): Variant;
function cu_tigetnum(const cap: AnsiString): Integer;
function cu_tigetflag(const cap: AnsiString): Integer;
function cu_tparm(s: TPyBytes; args: TPyList): Variant;
function cu_putp(s: TPyBytes): Integer;
{ [r, g, b] or [foreground, background], None for an error }
function cu_color(n: Integer): Variant;
function cu_pair(n: Integer): Variant;
function cu_getmouse: Variant;
function cu_ungetmouse(id, x, y, z: Integer; state: LongWord): Integer;
{ [what is there, what there was] }
function cu_mousemask(mask: LongWord): TPyList;
{ [y, x] }
function cu_getsyx: TPyList;
function cu_setsyx(y, x: Integer): Integer;
function cu_putwin(w: NativeInt): Variant;
function cu_getwin(data: TPyBytes): NativeInt;

implementation

uses platform;

type
  TWide = array[0..63] of Integer;
  PWide = ^Integer;
  PWord32 = ^LongWord;
  PNative = ^NativeInt;

function setlocale(category: Integer; name: PChar): PChar; cdecl; external 'libc.so.6';
function dlsym(handle: Pointer; name: PChar): Pointer; cdecl; external 'libc.so.6';
function setenv(name, value: PChar; over: Integer): Integer; cdecl; external 'libc.so.6';
function unsetenv(name: PChar): Integer; cdecl; external 'libc.so.6';
function fflush(f: Pointer): Integer; cdecl; external 'libc.so.6';
function tmpfile: Pointer; cdecl; external 'libc.so.6';
function fclose(f: Pointer): Integer; cdecl; external 'libc.so.6';
function fread(p: Pointer; size, n: NativeInt; f: Pointer): NativeInt; cdecl; external 'libc.so.6';
function fwrite(p: Pointer; size, n: NativeInt; f: Pointer): NativeInt; cdecl; external 'libc.so.6';
procedure rewind(f: Pointer); cdecl; external 'libc.so.6';
function setupterm(term: PChar; fd: Integer; var err: Integer): Integer; cdecl; external 'libncursesw.so.6';
function setcchar(cell, text: Pointer; attr: LongWord; pair: SmallInt; opts: Pointer): Integer; cdecl; external 'libncursesw.so.6';
function wadd_wch(w: NativeInt; cell: Pointer): Integer; cdecl; external 'libncursesw.so.6';
function wecho_wchar(w: NativeInt; cell: Pointer): Integer; cdecl; external 'libncursesw.so.6';
function wins_wch(w: NativeInt; cell: Pointer): Integer; cdecl; external 'libncursesw.so.6';
function wbkgrnd(w: NativeInt; cell: Pointer): Integer; cdecl; external 'libncursesw.so.6';
procedure wbkgrndset(w: NativeInt; cell: Pointer); cdecl; external 'libncursesw.so.6';
function whline_set(w: NativeInt; cell: Pointer; n: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wvline_set(w: NativeInt; cell: Pointer; n: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wborder_set(w: NativeInt; a, b, c, d, e, f, g, h: Pointer): Integer; cdecl; external 'libncursesw.so.6';
function waddnwstr(w: NativeInt; text: Pointer; n: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wins_nwstr(w: NativeInt; text: Pointer; n: Integer): Integer; cdecl; external 'libncursesw.so.6';
function winnstr(w: NativeInt; p: Pointer; n: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wgetnstr(w: NativeInt; p: Pointer; n: Integer): Integer; cdecl; external 'libncursesw.so.6';
function wget_wch(w: NativeInt; var c: LongWord): Integer; cdecl; external 'libncursesw.so.6';
function unctrl(c: LongWord): PChar; cdecl; external 'libncursesw.so.6';
function keyname(c: Integer): PChar; cdecl; external 'libncursesw.so.6';
function longname: PChar; cdecl; external 'libncursesw.so.6';
function termname: PChar; cdecl; external 'libncursesw.so.6';
function tigetstr(cap: PChar): Pointer; cdecl; external 'libncursesw.so.6';
function tigetnum(cap: PChar): Integer; cdecl; external 'libncursesw.so.6';
function tigetflag(cap: PChar): Integer; cdecl; external 'libncursesw.so.6';
function tiparm(s: PChar; a, b, c, d, e, f, g, h, i: Integer): PChar; cdecl; external 'libncursesw.so.6';
function putp(s: PChar): Integer; cdecl; external 'libncursesw.so.6';
function extended_color_content(n: Integer; var r, g, b: Integer): Integer; cdecl; external 'libncursesw.so.6';
function extended_pair_content(n: Integer; var f, b: Integer): Integer; cdecl; external 'libncursesw.so.6';
function getmouse(ev: Pointer): Integer; cdecl; external 'libncursesw.so.6';
function ungetmouse(ev: Pointer): Integer; cdecl; external 'libncursesw.so.6';
function mousemask(mask: LongWord; var old: LongWord): LongWord; cdecl; external 'libncursesw.so.6';
function putwin(w: NativeInt; f: Pointer): Integer; cdecl; external 'libncursesw.so.6';
function getwin(f: Pointer): NativeInt; cdecl; external 'libncursesw.so.6';

constructor TCuWin.Create(handle: NativeInt);
begin
  H := handle;
end;

destructor TCuWin.Destroy;
var n: Integer;
begin
  if H <> 0 then n := delwin(H);
  H := 0;
  inherited Destroy;
end;

function cu_own(handle: NativeInt): TCuWin;
begin
  cu_own := TCuWin.Create(handle);
end;

procedure cu_setenv(const name: AnsiString; const value: Variant);
var s: AnsiString; n: Integer;
begin
  if pyvartag(value) = 0 then n := unsetenv(PChar(name))
  else
  begin
    s := value;
    n := setenv(PChar(name), PChar(s), 1);
  end;
end;

procedure cu_locale;
var p: PChar;
begin
  p := setlocale(0, '');                     { LC_CTYPE }
end;

function cu_setupterm(const term: Variant; fd: Integer): Integer;
var err: Integer; s: AnsiString; p: PChar;
begin
  p := nil;
  if pyvartag(term) <> 0 then begin s := term; p := PChar(s); end;
  err := 0;
  if setupterm(p, fd, err) = 0 then cu_setupterm := 0
  else if err = 1 then cu_setupterm := 1
  else if err = 0 then cu_setupterm := 2
  else cu_setupterm := 3;
end;

function cu_number(const name: AnsiString): Integer;
var p: Pointer;
begin
  p := dlsym(nil, PChar(name));
  if p = nil then cu_number := -1 else cu_number := PWide(p)^;
end;

function cu_acs(c: Integer): LongWord;
var p: Pointer;
begin
  p := dlsym(nil, 'acs_map');
  if p = nil then cu_acs := 0 else cu_acs := PWord32(NativeInt(p) + 4 * c)^;
end;

procedure Cell(var c: TWide; code: Integer; attr: LongWord);
var t: array[0..1] of Integer; n: Integer;
begin
  t[0] := code;
  t[1] := 0;
  n := setcchar(@c[0], @t[0], attr, SmallInt((attr shr 8) and $FF), nil);
end;

function cu_put(what: Integer; w: NativeInt; code: Integer; attr: LongWord; n: Integer): Integer;
var c: TWide;
begin
  Cell(c, code, attr);
  cu_put := 0;
  case what of
    0: cu_put := wadd_wch(w, @c[0]);
    1: cu_put := wecho_wchar(w, @c[0]);
    2: cu_put := wins_wch(w, @c[0]);
    3: cu_put := wbkgrnd(w, @c[0]);
    4: wbkgrndset(w, @c[0]);
    5: cu_put := whline_set(w, @c[0], n);
    6: cu_put := wvline_set(w, @c[0], n);
  end;
end;

function cu_border(w: NativeInt; codes: TPyList): Integer;
var c: array[0..7] of TWide; p: array[0..7] of Pointer; i: Integer; v: Int64;
begin
  for i := 0 to 7 do
  begin
    p[i] := nil;                             { the usual one }
    v := pyvar_to_int(codes.at(i));
    if v <> 0 then
    begin
      Cell(c[i], Integer(v), 0);
      p[i] := @c[i][0];
    end;
  end;
  cu_border := wborder_set(w, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]);
end;

{ UTF-8 as C's wide characters, a zero behind them; answers how many }
function Widen(const s: AnsiString; var b: AnsiString): Integer;
var i, n, c, more: Integer;
begin
  SetLength(b, 4 * (Length(s) + 1));
  i := 1;
  n := 0;
  while i <= Length(s) do
  begin
    c := Ord(s[i]);
    Inc(i);
    more := 0;
    if c >= $F0 then begin c := c and 7; more := 3; end
    else if c >= $E0 then begin c := c and 15; more := 2; end
    else if c >= $C0 then begin c := c and 31; more := 1; end;
    while (more > 0) and (i <= Length(s)) do
    begin
      c := (c shl 6) or (Ord(s[i]) and 63);
      Inc(i);
      Dec(more);
    end;
    PWide(@b[4 * n + 1])^ := c;
    Inc(n);
  end;
  PWide(@b[4 * n + 1])^ := 0;
  Widen := n;
end;

function cu_addstr(w: NativeInt; const text: AnsiString; n: Integer): Integer;
var b: AnsiString; k: Integer;
begin
  k := Widen(text, b);
  if (n >= 0) and (n < k) then k := n;
  cu_addstr := waddnwstr(w, @b[1], k);
end;

function cu_insstr(w: NativeInt; const text: AnsiString; n: Integer): Integer;
var b: AnsiString; k: Integer;
begin
  k := Widen(text, b);
  if (n >= 0) and (n < k) then k := n;
  cu_insstr := wins_nwstr(w, @b[1], k);
end;

function BytesOf(p: Pointer; n: Integer): TPyBytes;
var b: TPyBytes;
begin
  b := TPyBytes.Create(n);
  if n > 0 then Move(p^, b.FData^, n);
  BytesOf := b;
end;

function CLen(p: Pointer): Integer;
var n: Integer;
begin
  n := 0;
  if p <> nil then
    while PByte(NativeInt(p) + n)^ <> 0 do Inc(n);
  CLen := n;
end;

function OfC(p: Pointer): TPyBytes;
begin
  OfC := BytesOf(p, CLen(p));
end;

function cu_instr(w: NativeInt; n: Integer): TPyBytes;
var s: AnsiString;
begin
  SetLength(s, n + 1);
  s[1] := #0;
  if winnstr(w, @s[1], n) < 0 then s[1] := #0;
  cu_instr := OfC(@s[1]);
end;

function cu_getstr(w: NativeInt; n: Integer): Variant;
var s: AnsiString; b: TPyBytes;
begin
  cu_getstr := pynone;
  SetLength(s, n + 1);
  s[1] := #0;
  if wgetnstr(w, @s[1], n) < 0 then Exit;
  b := OfC(@s[1]);
  cu_getstr := TObject(b);
  PXXObjRelease(Pointer(b));
end;

function cu_get_wch(w: NativeInt): TPyList;
var l: TPyList; c: LongWord; rc: Integer;
begin
  l := TPyList.Create;
  c := 0;
  rc := wget_wch(w, c);
  if rc = 256 then l.append(pyvar_of_int(1))
  else if rc = 0 then l.append(pyvar_of_int(0))
  else l.append(pyvar_of_int(-1));
  l.append(pyvar_of_int(c));
  cu_get_wch := l;
end;

function cu_wait(ms: Integer): Boolean;
begin
  cu_wait := PalPoll(0, PAL_POLL_IN, ms) >= 0;
  pysig_poll;
end;

function cu_unctrl(c: LongWord): TPyBytes;
begin
  cu_unctrl := OfC(unctrl(c));
end;

function cu_keyname(c: Integer): Variant;
var p: PChar; b: TPyBytes;
begin
  cu_keyname := pynone;
  p := keyname(c);
  if p = nil then Exit;
  b := OfC(p);
  cu_keyname := TObject(b);
  PXXObjRelease(Pointer(b));
end;

function cu_longname: TPyBytes;
begin
  cu_longname := OfC(longname);
end;

function cu_termname: TPyBytes;
begin
  cu_termname := OfC(termname);
end;

function cu_tigetstr(const cap: AnsiString): Variant;
var p: Pointer; b: TPyBytes;
begin
  cu_tigetstr := pynone;
  p := tigetstr(PChar(cap));
  if (p = nil) or (NativeInt(p) = -1) then Exit;
  b := OfC(p);
  cu_tigetstr := TObject(b);
  PXXObjRelease(Pointer(b));
end;

function cu_tigetnum(const cap: AnsiString): Integer;
begin
  cu_tigetnum := tigetnum(PChar(cap));
end;

function cu_tigetflag(const cap: AnsiString): Integer;
begin
  cu_tigetflag := tigetflag(PChar(cap));
end;

function Raw(b: TPyBytes): AnsiString;
var s: AnsiString;
begin
  SetLength(s, b.count);
  if b.count > 0 then Move(b.FData^, s[1], b.count);
  Raw := s;
end;

function cu_tparm(s: TPyBytes; args: TPyList): Variant;
var a: array[0..8] of Integer; i: Integer; p: PChar; t: AnsiString; b: TPyBytes;
begin
  cu_tparm := pynone;
  for i := 0 to 8 do
  begin
    a[i] := 0;
    if i < args.count then a[i] := Integer(pyvar_to_int(args.at(i)));
  end;
  t := Raw(s);
  p := tiparm(PChar(t), a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8]);
  if p = nil then Exit;
  b := OfC(p);
  cu_tparm := TObject(b);
  PXXObjRelease(Pointer(b));
end;

function cu_putp(s: TPyBytes): Integer;
var t: AnsiString; n: Integer;
begin
  t := Raw(s);
  cu_putp := putp(PChar(t));
  n := fflush(nil);                          { C's stdout, which nobody else flushes }
end;

function cu_color(n: Integer): Variant;
var r, g, b: Integer; l: TPyList;
begin
  cu_color := pynone;
  if extended_color_content(n, r, g, b) < 0 then Exit;
  l := TPyList.Create;
  l.append(pyvar_of_int(r));
  l.append(pyvar_of_int(g));
  l.append(pyvar_of_int(b));
  cu_color := TObject(l);
  PXXObjRelease(Pointer(l));
end;

function cu_pair(n: Integer): Variant;
var f, b: Integer; l: TPyList;
begin
  cu_pair := pynone;
  if extended_pair_content(n, f, b) < 0 then Exit;
  l := TPyList.Create;
  l.append(pyvar_of_int(f));
  l.append(pyvar_of_int(b));
  cu_pair := TObject(l);
  PXXObjRelease(Pointer(l));
end;

{ MEVENT: a short, three ints, the state }
function cu_getmouse: Variant;
var e: TWide; l: TPyList;
begin
  cu_getmouse := pynone;
  e[0] := 0;
  if getmouse(@e[0]) < 0 then Exit;
  l := TPyList.Create;
  l.append(pyvar_of_int(SmallInt(e[0] and $FFFF)));
  l.append(pyvar_of_int(e[1]));
  l.append(pyvar_of_int(e[2]));
  l.append(pyvar_of_int(e[3]));
  l.append(pyvar_of_int(LongWord(e[4])));
  cu_getmouse := TObject(l);
  PXXObjRelease(Pointer(l));
end;

function cu_ungetmouse(id, x, y, z: Integer; state: LongWord): Integer;
var e: TWide;
begin
  e[0] := id and $FFFF;
  e[1] := x;
  e[2] := y;
  e[3] := z;
  e[4] := Integer(state);
  cu_ungetmouse := ungetmouse(@e[0]);
end;

function cu_mousemask(mask: LongWord): TPyList;
var l: TPyList; old: LongWord;
begin
  old := 0;
  l := TPyList.Create;
  l.append(pyvar_of_int(mousemask(mask, old)));
  l.append(pyvar_of_int(old));
  cu_mousemask := l;
end;

function NewScr: NativeInt;
var p: Pointer;
begin
  p := dlsym(nil, 'newscr');
  if p = nil then NewScr := 0 else NewScr := PNative(p)^;
end;

function cu_getsyx: TPyList;
var l: TPyList; w: NativeInt;
begin
  w := NewScr;
  l := TPyList.Create;
  l.append(pyvar_of_int(getcury(w)));
  l.append(pyvar_of_int(getcurx(w)));
  cu_getsyx := l;
end;

function cu_setsyx(y, x: Integer): Integer;
var w: NativeInt; n: Integer;
begin
  w := NewScr;
  if (y = -1) and (x = -1) then cu_setsyx := leaveok(w, True)
  else
  begin
    n := leaveok(w, False);
    cu_setsyx := wmove(w, y, x);
  end;
end;

function cu_putwin(w: NativeInt): Variant;
var f: Pointer; s, all: AnsiString; n: NativeInt; b: TPyBytes; k: Integer;
begin
  cu_putwin := pynone;
  f := tmpfile;
  if f = nil then Exit;
  if putwin(w, f) >= 0 then
  begin
    rewind(f);
    all := '';
    SetLength(s, 8192);
    repeat
      n := fread(@s[1], 1, 8192, f);
      if n > 0 then all := all + Copy(s, 1, Integer(n));
    until n <= 0;
    b := BytesOf(PChar(all), Length(all));
    cu_putwin := TObject(b);
    PXXObjRelease(Pointer(b));
  end;
  k := fclose(f);
end;

function cu_getwin(data: TPyBytes): NativeInt;
var f: Pointer; n: NativeInt; k: Integer;
begin
  cu_getwin := 0;
  f := tmpfile;
  if f = nil then Exit;
  if data.count > 0 then n := fwrite(data.FData, 1, data.count, f);
  rewind(f);
  cu_getwin := getwin(f);
  k := fclose(f);
end;

end.
