{ SPDX-License-Identifier: Zlib }
unit crt;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The console unit of Turbo Pascal and FPC, on an ANSI terminal.

  Write and WriteLn go straight to the terminal; nothing here sees them. So:
  - a change of TextAttr itself takes effect with the next TextColor and so on;
  - WhereX and WhereY ask the terminal;
  - Window limits the lines that scroll, and GotoXY counts from its corner, but
    text that runs past the right edge of a narrow window is not wrapped in it.
  When standard output is no terminal, no control codes are written, as in FPC.
  feature-p-crt-and-termio }

interface

const
  { modes }
  BW40 = 0; CO40 = 1; BW80 = 2; CO80 = 3; Mono = 7; Font8x8 = 256;
  C40 = CO40; C80 = CO80;
  { colours }
  Black = 0; Blue = 1; Green = 2; Cyan = 3; Red = 4; Magenta = 5; Brown = 6; LightGray = 7;
  DarkGray = 8; LightBlue = 9; LightGreen = 10; LightCyan = 11; LightRed = 12;
  LightMagenta = 13; Yellow = 14; White = 15;
  Blink = 128;

type
  TCrtCoord = 1..255;

var
  CheckBreak: Boolean = True;
  CheckEOF: Boolean = False;
  DirectVideo: Boolean = False;
  CheckSnow: Boolean = False;
  LastMode: Word = 3;
  TextAttr: Byte = $07;
  WindMin: Word = 0;
  WindMax: Word = $184F;
  { 1-based, for screens beyond 255 }
  WindMinX: LongWord = 1;
  WindMaxX: LongWord = 80;
  WindMinY: LongWord = 1;
  WindMaxY: LongWord = 25;

procedure AssignCrt(var F: Text);
function KeyPressed: Boolean;
{ a function key or arrow gives #0 and then its scan code }
function ReadKey: Char;
procedure TextMode(Mode: Word);
procedure Window(X1, Y1, X2, Y2: Byte);
procedure GotoXY(X, Y: TCrtCoord);
function WhereX: TCrtCoord;
function WhereY: TCrtCoord;
procedure ClrScr;
procedure ClrEol;
procedure InsLine;
procedure DelLine;
procedure TextColor(Color: Byte);
procedure TextBackground(Color: Byte);
procedure LowVideo;
procedure HighVideo;
procedure NormVideo;
procedure Delay(MS: Word);
procedure Sound(Hz: Word);
procedure NoSound;

procedure CursorOn;
procedure CursorOff;
procedure CursorBig;

implementation

uses platform, termio;

const
  KEYQ = 64;

var
  ScrW: Integer = 80;
  ScrH: Integer = 25;
  OutTty, InTty: Boolean;
  Saved: TermIOS;
  Raw: Boolean = False;
  Keys: array[0..KEYQ - 1] of Char;   { a ring; KeyN from KeyAt on }
  KeyAt: Integer = 0;
  KeyN: Integer = 0;
{$ifdef PXX_BUILTIN_STDIN_HOOK}
  NextTake: function: Int64;
{$endif}

procedure Send(const s: AnsiString);
begin
  if OutTty and (Length(s) > 0) then PalWrite(1, @s[1], Length(s));
end;

function Num(n: Integer): AnsiString;
begin
  Str(n, Result);
end;

{ ---- the keyboard ---- }

procedure SetRaw(on_: Boolean);
var t: TermIOS;
begin
  if (on_ = Raw) or not InTty then Exit;
  Raw := on_;
  if on_ then
  begin
    if TCGetAttr(0, Saved) <> 0 then begin InTty := False; Raw := False; Exit; end;
    t := Saved;
    CFMakeRaw(t);
    t.c_oflag := Saved.c_oflag;   { a line feed still starts a new line }
    TCSetAttr(0, TCSANOW, t);
  end
  else
    TCSetAttr(0, TCSANOW, Saved);
end;

procedure PushKey(c: Char);
begin
  if KeyN = KEYQ then Exit;
  Keys[(KeyAt + KeyN) mod KEYQ] := c;
  Inc(KeyN);
end;

procedure PushExt(code: Integer);
begin
  if code = 0 then Exit;
  PushKey(#0);
  PushKey(Chr(code));
end;

function PopKey: Char;
begin
  Result := Keys[KeyAt];
  KeyAt := (KeyAt + 1) mod KEYQ;
  Dec(KeyN);
end;

{ a byte of input is there within ms milliseconds; -1 = wait for it }
function Waiting(ms: Integer): Boolean;
begin
  Result := PalPoll(0, 1, ms) > 0;
end;

function GetByte(var c: Char): Boolean;
begin
  Result := PalRead(0, @c, 1) = 1;
end;

{ the scan code of Alt with a letter or digit }
function AltKey(c: Char): Integer;
const
  ROWS = '1234567890-=qwertyuiop..asdfghjkl.....zxcvbnm';
var p: Integer;
begin
  p := Pos(c, ROWS);
  if (p = 0) or (c = '.') then Result := 0
  else if p <= 12 then Result := 119 + p
  else if p <= 24 then Result := p + 3
  else Result := p + 5;
end;

{ ESC [ n ~ and ESC [ n ; m ~ }
function TildeKey(n: Integer): Integer;
begin
  case n of
    1, 7: Result := 71;
    2: Result := 82;
    3: Result := 83;
    4, 8: Result := 79;
    5: Result := 73;
    6: Result := 81;
    11..15: Result := 48 + n;        { F1..F5 }
    17..21: Result := 47 + n;        { F6..F10 }
    23, 24: Result := 110 + n;       { F11, F12 }
    25, 26: Result := 61 + n;        { shift F3, F4 }
    28, 29: Result := 60 + n;
    31..34: Result := 59 + n;
  else
    Result := 0;
  end;
end;

function LetterKey(c: Char; ctrl: Boolean): Integer;
begin
  Result := 0;
  case c of
    'A': Result := 72;
    'B': Result := 80;
    'C': if ctrl then Result := 116 else Result := 77;
    'D': if ctrl then Result := 115 else Result := 75;
    'H': if ctrl then Result := 119 else Result := 71;
    'F', 'K': if ctrl then Result := 117 else Result := 79;
    'P': Result := 59;
    'Q': Result := 60;
    'R': Result := 61;
    'S': Result := 62;
    'Z': Result := 15;               { shift tab }
  end;
end;

procedure ReadEscape;
var c: Char; n, m: Integer; second: Boolean;
begin
  if not Waiting(25) or not GetByte(c) then begin PushKey(#27); Exit; end;
  if c = 'O' then
  begin
    if Waiting(25) and GetByte(c) then PushExt(LetterKey(c, False));
    Exit;
  end;
  if c <> '[' then
  begin
    if AltKey(c) > 0 then PushExt(AltKey(c))
    else begin PushKey(#27); PushKey(c); end;
    Exit;
  end;
  n := 0; m := 0; second := False;
  while Waiting(25) and GetByte(c) do
    case c of
      '0'..'9': if second then m := m * 10 + Ord(c) - 48 else n := n * 10 + Ord(c) - 48;
      ';': second := True;
      '~': begin PushExt(TildeKey(n)); Exit; end;
      '[':                           { the Linux console's F1..F5 }
        begin
          if Waiting(25) and GetByte(c) and (c >= 'A') and (c <= 'E') then PushExt(Ord(c) - 6);
          Exit;
        end;
    else
      PushExt(LetterKey(c, m = 5));
      Exit;
    end;
end;

procedure ReadOne;
var c: Char;
begin
  if not GetByte(c) then PushKey(#26)
  else if c = #27 then ReadEscape
  else if (c = #127) and InTty then PushKey(#8)
  else PushKey(c);
end;

function KeyPressed: Boolean;
begin
  SetRaw(True);
  Result := (KeyN > 0) or Waiting(0);
end;

function ReadKey: Char;
begin
  SetRaw(True);
  while KeyN = 0 do ReadOne;
  Result := PopKey;
end;

{$ifdef PXX_BUILTIN_STDIN_HOOK}
{ ReadLn is about to read: the line editor of the terminal comes back }
function TakeKeys: Int64;
begin
  SetRaw(False);
  if NextTake <> nil then Result := NextTake() else Result := -1;
end;
{$endif}

{ ---- the screen ---- }

{ where the cursor is, 1-based on the whole screen; keys typed meanwhile are kept }
procedure Where(var x, y: Integer);
var c: Char; n, m: Integer; was, isReply: Boolean; seen: AnsiString; i: Integer;
begin
  x := WindMinX; y := WindMinY;
  if not (OutTty and InTty) then Exit;
  was := Raw;
  SetRaw(True);
  Send(#27'[6n');
  while Waiting(500) and GetByte(c) do
  begin
    if c <> #27 then begin PushKey(c); Continue; end;
    n := 0; m := 0; isReply := False; seen := #27;
    while Waiting(100) and GetByte(c) do
    begin
      seen := seen + c;
      if (c = '[') and (Length(seen) = 2) then Continue
      else if (c >= '0') and (c <= '9') then n := n * 10 + Ord(c) - 48
      else if c = ';' then begin m := n; n := 0; end
      else begin isReply := (c = 'R') and (m > 0); Break; end;
    end;
    if isReply then
    begin
      y := m; x := n;
      Break;
    end;
    for i := 1 to Length(seen) do PushKey(seen[i]);
  end;
  if not was then SetRaw(False);
end;

function WhereX: TCrtCoord;
var x, y: Integer;
begin
  Where(x, y);
  x := x - Integer(WindMinX) + 1;
  if x < 1 then x := 1;
  if x > 255 then x := 255;
  Result := x;
end;

function WhereY: TCrtCoord;
var x, y: Integer;
begin
  Where(x, y);
  y := y - Integer(WindMinY) + 1;
  if y < 1 then y := 1;
  if y > 255 then y := 255;
  Result := y;
end;

procedure MoveTo(x, y: Integer);
begin
  Send(#27'[' + Num(y) + ';' + Num(x) + 'H');
end;

procedure GotoXY(X, Y: TCrtCoord);
begin
  if (X > WindMaxX - WindMinX + 1) or (Y > WindMaxY - WindMinY + 1) then Exit;
  MoveTo(Integer(X) + Integer(WindMinX) - 1, Integer(Y) + Integer(WindMinY) - 1);
end;

{ the colours of the PC in the order of ANSI }
procedure ShowAttr;
const ANSI: array[0..7] of Char = ('0', '4', '2', '6', '1', '5', '3', '7');
var s: AnsiString; fg, bg: Integer;
begin
  fg := TextAttr and 7;
  bg := (TextAttr shr 4) and 7;
  s := #27'[0';
  if TextAttr and 8 <> 0 then s := s + ';1';
  if TextAttr and Blink <> 0 then s := s + ';5';
  if fg <> LightGray then s := s + ';3' + ANSI[fg];
  if bg <> Black then s := s + ';4' + ANSI[bg];
  Send(s + 'm');
end;

procedure TextColor(Color: Byte);
begin
  TextAttr := (Color and $8F) or (TextAttr and $70);
  ShowAttr;
end;

procedure TextBackground(Color: Byte);
begin
  TextAttr := ((Color and 7) shl 4) or (TextAttr and $8F);
  ShowAttr;
end;

procedure HighVideo;
begin
  TextAttr := TextAttr or $08;
  ShowAttr;
end;

procedure LowVideo;
begin
  TextAttr := TextAttr and $F7;
  ShowAttr;
end;

procedure NormVideo;
begin
  TextAttr := $07;
  ShowAttr;
end;

function FullWidth: Boolean;
begin
  Result := (WindMinX = 1) and (WindMaxX = LongWord(ScrW));
end;

{ clears n cells from the cursor on and leaves it where it is }
procedure Blank(n: Integer);
begin
  Send(#27'[' + Num(n) + 'X');
end;

procedure ClrScr;
var y: Integer;
begin
  ShowAttr;
  if FullWidth and (WindMinY = 1) and (WindMaxY = LongWord(ScrH)) then
    Send(#27'[H'#27'[2J')
  else
  begin
    for y := WindMinY to WindMaxY do
    begin
      MoveTo(WindMinX, y);
      Blank(WindMaxX - WindMinX + 1);
    end;
    MoveTo(WindMinX, WindMinY);
  end;
end;

procedure ClrEol;
var x, y: Integer;
begin
  if WindMaxX = LongWord(ScrW) then Send(#27'[K')
  else
  begin
    Where(x, y);
    if x <= Integer(WindMaxX) then Blank(Integer(WindMaxX) - x + 1);
  end;
end;

procedure InsLine;
begin
  Send(#27'[L');
end;

procedure DelLine;
begin
  Send(#27'[M');
end;

procedure Window(X1, Y1, X2, Y2: Byte);
begin
  if (X1 < 1) or (Y1 < 1) or (X1 > X2) or (Y1 > Y2) or (X2 > ScrW) or (Y2 > ScrH) then Exit;
  WindMinX := X1; WindMinY := Y1; WindMaxX := X2; WindMaxY := Y2;
  WindMin := ((Y1 - 1) shl 8) or (X1 - 1);
  WindMax := ((Y2 - 1) shl 8) or (X2 - 1);
  if (Y1 = 1) and (Y2 = ScrH) then Send(#27'[r')
  else Send(#27'[' + Num(Y1) + ';' + Num(Y2) + 'r');
  GotoXY(1, 1);
end;

procedure TextMode(Mode: Word);
var w, h: Integer;
begin
  LastMode := Mode;
  TextAttr := $07;
  w := ScrW; h := ScrH;
  if w > 255 then w := 255;
  if h > 255 then h := 255;
  Window(1, 1, w, h);
  ClrScr;
end;

procedure AssignCrt(var F: Text);
begin
  Assign(F, '/dev/tty');
end;

procedure Delay(MS: Word);
begin
  PalNanosleep(MS div 1000, Int64(MS mod 1000) * 1000000);
end;

procedure Sound(Hz: Word);
begin
  if Hz > 0 then Send(#7);
end;

procedure NoSound;
begin
end;

procedure CursorOn;
begin
  Send(#27'[?25h');
end;

procedure CursorOff;
begin
  Send(#27'[?25l');
end;

procedure CursorBig;
begin
  CursorOn;
end;

var size: TWinSize;

initialization
  OutTty := IsATTY(1) = 1;
  InTty := IsATTY(0) = 1;
  if OutTty and (PalIoctl(1, TIOCGWINSZ, @size) >= 0) and (size.ws_col > 0) and (size.ws_row > 0) then
  begin
    ScrW := size.ws_col;
    ScrH := size.ws_row;
  end;
  WindMaxX := ScrW;
  WindMaxY := ScrH;
  if ScrW > 255 then WindMax := 254 else WindMax := ScrW - 1;
  if ScrH > 255 then WindMax := WindMax or (254 shl 8) else WindMax := WindMax or ((ScrH - 1) shl 8);
{$ifdef PXX_BUILTIN_STDIN_HOOK}
  NextTake := PXXStdinTakeHook;
  PXXStdinTakeHook := @TakeKeys;
{$endif}
finalization
  SetRaw(False);
  if (WindMinY > 1) or (WindMaxY < LongWord(ScrH)) then Send(#27'[r');
end.
