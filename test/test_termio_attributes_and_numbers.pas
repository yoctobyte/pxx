{ CFMakeRaw, speeds, errors }
uses termio;
var t: TermIOS; w: TWinSize;
begin
  FillChar(t, SizeOf(t), 255); CFMakeRaw(t); WriteLn(SizeOf(t), ' ', t.c_iflag, ' ', t.c_oflag, ' ', t.c_cflag, ' ', t.c_lflag, ' ', t.c_cc[VMIN], t.c_cc[VTIME]);
  CFSetOSpeed(t, B115200); WriteLn(t.c_cflag, ' ', SizeOf(w), ' ', TIOCGWINSZ, ' ', CRTSCTS, ' ', NCCS);
  WriteLn(TCGetAttr(77, t), TCSetAttr(77, TCSANOW, t), TCSetAttr(0, 9, t), IsATTY(77));
end.
