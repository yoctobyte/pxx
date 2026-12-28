{ GetOpt and GetLongOpts; the program runs itself with each command line }
{$mode objfpc}{$H+}
uses SysUtils, Process, getopts;
var c: Char; o: array[1..6] of TOption; li: LongInt; f: Char; i: Integer;
procedure Try1(const a: array of string);
var s: string; i: Integer;
begin
  for i := 0 to High(a) do Write(a[i], ' ');
  RunCommand(ParamStr(0), a, s); Write('=> ', s);
end;
begin
  if ParamCount = 0 then
  begin
    Try1(['-a', '-b', 'x', 'y', 'S']);
    Try1(['-abx', '-d', 'S']);
    Try1(['x', '-a', 'y', '-d', 'z', 'S']);
    Try1(['-cfoo', '-c', 'bar', 'S']);
    Try1(['-c', '-a', 'S']);
    Try1(['-q', '-a', 'S']);
    Try1(['-a', '--', '-d', 'x', 'S']);
    Try1(['-', '-a', 'S']);
    Try1(['S']);
    Try1(['-ab', 'S']);
    Try1(['--verbose', '--file=x', '--file', 'y']);
    Try1(['--ver']);
    Try1(['--verb', '-a']);
    Try1(['--fil']);
    Try1(['--level', '--level=3', '--flagged']);
    Try1(['--verbose=1']);
    Try1(['--nope']);
    Try1(['x', '--verbose', 'y', '-a']);
    Try1(['-a', '--version', 'z', '--', '--file']);
    Try1(['-bfoo', '--file']);
    Exit;
  end;
  f := '-'; OptErr := False; o[1].SetOption('verbose', 0, nil, 'v'); o[2].SetOption('file', 1, nil, 'F'); o[3].SetOption('level', 2, nil, 'l'); o[4].SetOption('flagged', 0, @f, 'x'); o[5].SetOption('version', 0, nil, 'V'); o[6].SetOption('');
  li := 0;
  if ParamStr(ParamCount) = 'S' then begin repeat c := GetOpt('ab:c::d'); if c <> EndOfOptions then WriteLn(c, ' [', OptArg, '] ', OptInd, ' ', OptOpt); until c = EndOfOptions; end
  else repeat c := GetLongOpts('ab:c::d', @o[1], li); if c <> EndOfOptions then WriteLn(Ord(c), c > ' ', ' [', OptArg, '] ', OptInd, ' ', li, ' ', f); until c = EndOfOptions;
  WriteLn('end ', OptInd, ' ', ParamCount);
end.
