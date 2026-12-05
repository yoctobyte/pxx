{ FileExists / DirectoryExists with fpc 3.2.2's FollowLink (default True),
  over a fixture the Makefile row builds in ParamStr(1): a file, a directory,
  a link to each, and a dangling link. With FollowLink = False a name that
  resolves to nothing still counts when it is a symlink. FPC finput.pas calls
  FileExists(name, false). Output is fpc 3.2.2's.
  feature-b-fileexists-and-directoryexists-take-followlink }
program fileexists_followlink;
uses sysutils;
const names: array[0..5] of string = ('f', 'd', 'lf', 'ld', 'dangle', 'absent');
var base: string; i: longint;
begin
  base := ParamStr(1) + '/';
  for i := 0 to High(names) do
    writeln(names[i]:7, ' ', FileExists(base + names[i]), ' ',
            FileExists(base + names[i], False), ' ', FileExists(base + names[i], True), ' ',
            DirectoryExists(base + names[i]), ' ', DirectoryExists(base + names[i], False));
  writeln(FileExists(''), ' ', FileExists('', False));
end.
