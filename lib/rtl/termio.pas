{ SPDX-License-Identifier: Zlib }
unit termio;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ FPC's termio for Linux: terminal attributes, window size and the ioctl numbers.
  The numbers are the kernel's generic ones, the same on x86, arm, aarch64 and
  riscv. feature-p-crt-and-termio }

interface

uses pxxcio, platform;

const
  NCCS = 32;
  TCGETS = $5401; TCSETS = $5402; TCSETSW = $5403; TCSETSF = $5404; TCGETA = $5405;
  TCSETA = $5406; TCSETAW = $5407; TCSETAF = $5408; TCSBRK = $5409; TCXONC = $540A;
  TCFLSH = $540B; TIOCEXCL = $540C; TIOCNXCL = $540D; TIOCSCTTY = $540E; TIOCGPGRP = $540F;
  TIOCSPGRP = $5410; TIOCOUTQ = $5411; TIOCSTI = $5412; TIOCGWINSZ = $5413;
  TIOCSWINSZ = $5414; TIOCMGET = $5415; TIOCMBIS = $5416; TIOCMBIC = $5417;
  TIOCMSET = $5418; TIOCGSOFTCAR = $5419; TIOCSSOFTCAR = $541A; FIONREAD = $541B;
  TIOCINQ = $541B; TIOCLINUX = $541C; TIOCCONS = $541D; TIOCGSERIAL = $541E;
  TIOCSSERIAL = $541F; TIOCPKT = $5420; FIONBIO = $5421; TIOCNOTTY = $5422;
  TIOCSETD = $5423; TIOCGETD = $5424; TCSBRKP = $5425; TIOCSBRK = $5427; TIOCCBRK = $5428;
  TIOCGSID = $5429; FIONCLEX = $5450; FIOCLEX = $5451; FIOASYNC = $5452; VINTR = 0;
  VQUIT = 1; VERASE = 2; VKILL = 3; VEOF = 4; VTIME = 5; VMIN = 6; VSWTC = 7; VSTART = 8;
  VSTOP = 9; VSUSP = $A; VEOL = $B; VREPRINT = $C; VDISCARD = $D; VWERASE = $E;
  VLNEXT = $F; VEOL2 = $10; IGNBRK = 1; BRKINT = 2; IGNPAR = 4; PARMRK = 8; INPCK = $10;
  ISTRIP = $20; INLCR = $40; IGNCR = $80; ICRNL = $100; IUCLC = $200; IXON = $400;
  IXANY = $800; IXOFF = $1000; IMAXBEL = $2000; IUTF8 = $4000; OPOST = 1; OLCUC = 2;
  ONLCR = 4; OCRNL = 8; ONOCR = $10; ONLRET = $20; OFILL = $40; OFDEL = $80; NLDLY = $100;
  NL0 = 0; NL1 = $100; CRDLY = $600; CR0 = 0; CR1 = $200; CR2 = $400; CR3 = $600;
  TABDLY = $1800; TAB0 = 0; TAB1 = $800; TAB2 = $1000; TAB3 = $1800; XTABS = $1800;
  BSDLY = $2000; BS0 = 0; BS1 = $2000; VTDLY = $4000; VT0 = 0; VT1 = $4000; FFDLY = $8000;
  FF0 = 0; FF1 = $8000; CBAUD = $100F; B0 = 0; B50 = 1; B75 = 2; B110 = 3; B134 = 4;
  B150 = 5; B200 = 6; B300 = 7; B600 = 8; B1200 = 9; B1800 = $A; B2400 = $B; B4800 = $C;
  B9600 = $D; B19200 = $E; B38400 = $F; EXTA = $E; EXTB = $F; CSIZE = $30; CS5 = 0;
  CS6 = $10; CS7 = $20; CS8 = $30; CSTOPB = $40; CREAD = $80; PARENB = $100; PARODD = $200;
  HUPCL = $400; CLOCAL = $800; CBAUDEX = $1000; B57600 = $1001; B115200 = $1002;
  B230400 = $1003; B460800 = $1004; B500000 = $1005; B576000 = $1006; B921600 = $1007;
  B1000000 = $1008; B1152000 = $1009; B1500000 = $100A; B2000000 = $100B; B2500000 = $100C;
  B3000000 = $100D; B3500000 = $100E; B4000000 = $100F; CMSPAR = $40000000;
  CRTSCTS = $80000000; ISIG = 1; ICANON = 2; XCASE = 4; ECHO = 8; ECHOE = $10; ECHOK = $20;
  ECHONL = $40; NOFLSH = $80; TOSTOP = $100; ECHOCTL = $200; ECHOPRT = $400; ECHOKE = $800;
  FLUSHO = $1000; PENDIN = $4000; IEXTEN = $8000; TCOOFF = 0; TCOON = 1; TCIOFF = 2;
  TCION = 3; TCIFLUSH = 0; TCOFLUSH = 1; TCIOFLUSH = 2; TCSANOW = 0; TCSADRAIN = 1;
  TCSAFLUSH = 2; TIOCM_LE = 1; TIOCM_DTR = 2; TIOCM_RTS = 4; TIOCM_ST = 8; TIOCM_SR = $10;
  TIOCM_CTS = $20; TIOCM_CAR = $40; TIOCM_RNG = $80; TIOCM_DSR = $100; TIOCM_CD = $40;
  TIOCM_RI = $80;

type
  TermIOS = record
    c_iflag, c_oflag, c_cflag, c_lflag: Cardinal;
    c_line: Byte;
    c_cc: array[0..NCCS - 1] of Byte;
    c_ispeed, c_ospeed: Cardinal;
  end;
  PTermIOS = ^TermIOS;
  TWinSize = record
    ws_row, ws_col, ws_xpixel, ws_ypixel: Word;
  end;
  PWinSize = ^TWinSize;

{ 0, or -1 when the handle is no terminal }
function TCGetAttr(fd: Integer; var tios: TermIOS): Integer;
function TCSetAttr(fd, OptAct: Integer; const tios: TermIOS): Integer;
procedure CFSetISpeed(var tios: TermIOS; speed: Cardinal);
procedure CFSetOSpeed(var tios: TermIOS; speed: Cardinal);
procedure CFMakeRaw(var tios: TermIOS);
function TCSendBreak(fd, duration: Integer): Integer;
function TCSetPGrp(fd, id: Integer): Integer;
function TCGetPGrp(fd: Integer; var id: Integer): Integer;
function TCDrain(fd: Integer): Integer;
function TCFlow(fd, act: Integer): Integer;
function TCFlush(fd, qsel: Integer): Integer;

{ 1 when the handle is a terminal, 0 otherwise }
function IsATTY(Handle: Integer): Integer;
function IsATTY(var f: Text): Integer;

implementation

function Ctl(fd: Integer; cmd: NativeInt; p: Pointer): Integer;
begin
  Result := PalIoctl(fd, cmd, p);
  if Result < 0 then Result := -1;
end;

function TCGetAttr(fd: Integer; var tios: TermIOS): Integer;
begin
  Result := Ctl(fd, TCGETS, @tios);
end;

function TCSetAttr(fd, OptAct: Integer; const tios: TermIOS): Integer;
var t: TermIOS;
begin
  Result := -1;
  if (OptAct < TCSANOW) or (OptAct > TCSAFLUSH) then Exit;
  t := tios;
  Result := Ctl(fd, TCSETS + OptAct, @t);
end;

procedure CFSetOSpeed(var tios: TermIOS; speed: Cardinal);
begin
  tios.c_cflag := (tios.c_cflag and not Cardinal(CBAUD)) or speed;
end;

procedure CFSetISpeed(var tios: TermIOS; speed: Cardinal);
begin
  CFSetOSpeed(tios, speed);
end;

procedure CFMakeRaw(var tios: TermIOS);
begin
  tios.c_iflag := tios.c_iflag and not Cardinal(IGNBRK or BRKINT or PARMRK or ISTRIP or
                                                INLCR or IGNCR or ICRNL or IXON);
  tios.c_oflag := tios.c_oflag and not Cardinal(OPOST);
  tios.c_lflag := tios.c_lflag and not Cardinal(ECHO or ECHONL or ICANON or ISIG or IEXTEN);
  tios.c_cflag := (tios.c_cflag and not Cardinal(CSIZE or PARENB)) or CS8;
  tios.c_cc[VMIN] := 1;
  tios.c_cc[VTIME] := 0;
end;

function TCSendBreak(fd, duration: Integer): Integer;
begin
  Result := Ctl(fd, TCSBRKP, Pointer(NativeInt(duration)));
end;

function TCSetPGrp(fd, id: Integer): Integer;
var v: Integer;
begin
  v := id;
  Result := Ctl(fd, TIOCSPGRP, @v);
end;

function TCGetPGrp(fd: Integer; var id: Integer): Integer;
begin
  Result := Ctl(fd, TIOCGPGRP, @id);
end;

function TCDrain(fd: Integer): Integer;
begin
  Result := Ctl(fd, TCSBRK, Pointer(1));
end;

function TCFlow(fd, act: Integer): Integer;
begin
  Result := Ctl(fd, TCXONC, Pointer(NativeInt(act)));
end;

function TCFlush(fd, qsel: Integer): Integer;
begin
  Result := Ctl(fd, TCFLSH, Pointer(NativeInt(qsel)));
end;

function IsATTY(Handle: Integer): Integer;
begin
  { the TCGETS ioctl, which is what libc does }
  IsATTY := __pxx_isatty(Handle);
end;

function IsATTY(var f: Text): Integer;
begin
  IsATTY := __pxx_isatty(f.Handle);
end;

end.
