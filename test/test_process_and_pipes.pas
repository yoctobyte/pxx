{ TProcess, RunCommand, CommandToList, pipe streams }
{$mode objfpc}{$H+}
uses Classes, SysUtils, Process, Pipes;
var p: TProcess; s, e: string; st: Integer; sl: TStringList; b: array[0..99] of Char; n: Integer; i: TInputPipeStream; o: TOutputPipeStream;
begin
  WriteLn(RunCommand('/bin/echo', ['hello', 'big world'], s), '[', s, ']'); WriteLn(RunCommand('echo', ['in path'], s), s); WriteLn(RunCommand('/bin/false', [], s), '[', s, ']'); WriteLn(RunCommand('/no/such', [], s));
  WriteLn(RunCommandInDir('/usr', 'pwd', [], s, st), s, st); WriteLn(RunCommandInDir('/', 'sh', ['-c', 'echo out; echo err >&2; exit 3'], s, st), s, st); WriteLn(RunCommand('sh', ['-c', 'echo out; echo err >&2'], s, [poStderrToOutPut]), s);
  p := TProcess.Create(nil); p.Executable := 'cat'; p.Options := [poUsePipes]; p.Execute; WriteLn(p.Running, p.ProcessID > 0); s := 'through cat'#10; p.Input.Write(s[1], Length(s)); p.CloseInput; p.WaitOnExit; WriteLn(p.Output.NumBytesAvailable); n := p.Output.Read(b, 100); SetString(s, b, n); Write(s); WriteLn(p.Running, p.ExitStatus, p.ExitCode); p.Free;
  p := TProcess.Create(nil); p.Executable := '/bin/sh'; p.Parameters.Add('-c'); p.Parameters.Add('echo $X; echo e >&2; exit 5'); p.Environment.Add('X=env'); p.Options := [poUsePipes, poWaitOnExit]; p.Execute; sl := TStringList.Create; sl.LoadFromStream(p.Output); Write(sl.Text); sl.LoadFromStream(p.Stderr); Write(sl.Text); WriteLn(p.ExitStatus); p.Free;
  p := TProcess.Create(nil); p.Executable := 'sleep'; p.Parameters.Add('20'); p.Execute; WriteLn(p.Running, p.WaitOnExit(20)); WriteLn(p.Terminate(0), p.Running, p.ExitStatus); p.Free;
  try p := TProcess.Create(nil); p.Executable := 'nosuchprog'; p.Execute; except on x: Exception do WriteLn(x.ClassName, ': ', x.Message); end; try p.Executable := '/no/x'; p.Execute; except on x: Exception do WriteLn(x.ClassName, ': ', x.Message); end; try p.Executable := ''; p.Execute; except on x: Exception do WriteLn(x.ClassName, ': ', x.Message); end; p.Free;
  sl.Clear; CommandToList('a "b c" d''e f'' "" g', sl); for s in sl do Write('<', s, '>'); WriteLn; CreatePipeStreams(i, o); o.WriteDWord(77); WriteLn(i.NumBytesAvailable, i.ReadDWord, i.Position); try i.Write(b, 1); except on x: Exception do WriteLn(x.ClassName, x.Message); end; try o.Seek(0, 0); except on x: Exception do WriteLn(x.ClassName, x.Message); end; i.Free; o.Free;
  p := TProcess.Create(nil); p.CommandLine := 'printf "%s-" x "y z"'; p.Options := [poUsePipes, poWaitOnExit]; p.Execute; sl.LoadFromStream(p.Output); WriteLn(sl[0], sl.Count); p.Free; sl.Free;
  WriteLn(RunCommand('seq', ['1', '50000'], s), Length(s)); WriteLn(RunCommand('echo old style', s), s); p := TProcess.Create(nil); p.Executable := 'echo'; p.Parameters.Add('direct'); p.Options := [poWaitOnExit]; p.Free;
end.
