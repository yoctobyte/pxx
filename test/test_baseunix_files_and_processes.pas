{ open, stat, links, pipe, fork, wait, kill }
{$mode objfpc}{$H+}
uses BaseUnix, SysUtils;
function TmpDir: string; begin Result := GetEnvironmentVariable('TESTMGR_TMP'); if Result = '' then Result := GetEnvironmentVariable('TESTTMP'); if Result = '' then Result := '/tmp'; end;
var N, M: string;
var fd, st, r: cint; b: array[0..15] of Char; i: stat; p: TFilDes; pid: TPid; s: string; t: TStat; k: Integer;
begin
  N := TmpDir + '/pxx_bux.tmp'; M := TmpDir + '/pxx_bux.lnk';
  fpUnlink(N); fpUnlink(M);
  fd := fpOpen(N, O_RDWR or O_CREAT or O_TRUNC, &600); WriteLn(fd > 2);
  s := 'hello world'; WriteLn(fpWrite(fd, s[1], Length(s)), ' ', fpWrite(fd, PChar('!!'), 2));
  WriteLn(fpLseek(fd, 6, SEEK_SET)); FillChar(b, SizeOf(b), 0); WriteLn(fpRead(fd, b, 5), ' ', PChar(@b[0]));
  WriteLn(fpFStat(fd, i), ' ', i.st_size, ' ', i.st_mode and S_IFMT = S_IFREG, ' ', i.st_mode and &777);
  WriteLn(fpFtruncate(fd, 4), fpClose(fd), ' ', fpClose(fd), ' ', fpgeterrno = ESysEBADF);
  WriteLn(fpStat(N, t), ' ', t.st_size, ' ', fpS_ISREG(t.st_mode), fpS_ISDIR(t.st_mode), ' ', t.st_nlink);
  WriteLn(fpSymlink(N, M), ' ', fpReadLink(M) = N, ' ', fpLstat(M, @t), ' ', fpS_ISLNK(t.st_mode));
  WriteLn(fpStat('/nonexistent/x', t), ' ', fpgeterrno = ESysENOENT, ' ', fpAccess(N, R_OK), ' ', fpChmod(N, &644));
  fpStat(N, t); WriteLn(t.st_mode and &777); WriteLn(fpUnlink(M), fpUnlink(N), fpUnlink(N));
  WriteLn(fpPipe(p)); 
  pid := fpFork;
  if pid = 0 then begin fpWrite(p[1], PChar('child'), 5); fpExit(3); end;
  WriteLn(fpWaitpid(pid, st, 0) = pid, ' ', wIfExited(st), ' ', wExitStatus(st)); FillChar(b, SizeOf(b), 0); r := fpRead(p[0], @b[0], 16); WriteLn(r, ' ', PChar(@b[0]));
  pid := fpFork; if pid = 0 then while True do fpSleep(1);
  WriteLn(fpKill(pid, SIGKILL)); fpWaitpid(pid, @st, 0); WriteLn(wIfSignaled(st), ' ', wTermSig(st), ' ', wIfExited(st));
  WriteLn(fpGetpid > 1, ' ', fpGetuid = fpGeteuid, ' ', fpTime > 1700000000, ' ', fpGetcwd <> '');
  k := fpMkdir('/nonexistent/x', &755); WriteLn(k);
end.
