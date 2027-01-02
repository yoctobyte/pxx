{ SPDX-License-Identifier: Zlib }
unit subprocess;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `subprocess` for the Nil-Python frontend — the "launch a program"
  slice.

  Named `subprocess` so `import subprocess` needs no frontend change (NilPy maps
  `import X` onto the unit resolver; see devdocs/dev/python-compat-tiers.md).

  THE SUBSET, stated plainly:

    subprocess.Popen(argv_list, stdout=, stderr=, stdin=, text=, cwd=)  -> a
      Popen object with `.pid`, `.args`, `.wait()`, `.poll()`, `.kill()`,
      `.terminate()`, `.communicate(timeout=)`, and `.stdin` / `.stdout` /
      `.stderr` for a PIPE. argv is a LIST, as in Python: the program is
      argv[0] and the rest are its arguments. No shell is involved, which
      matches `shell=False`, CPython's default and the safe one. A program
      that is not found raises FileNotFoundError, as CPython's Popen does.
    subprocess.run(argv_list, capture_output=, stdout=, stderr=, stdin=, text=,
      timeout=, check=, cwd=) -> waits, and returns a CompletedProcess with
      `.args`, `.returncode`, `.stdout`, `.stderr` and `.check_returncode()`.
      timeout= kills the child (SIGKILL) and raises TimeoutExpired, as CPython
      does; check=True raises CalledProcessError on a non-zero exit.
    subprocess.call / check_call(argv, ..) -> the return code directly;
    check_output -> what the program wrote; getoutput / getstatusoutput(cmd).
    shell=True runs a string with /bin/sh -c; env= takes a dict; input= is fed
    to stdin.
    subprocess.DEVNULL / PIPE / STDOUT — the constants. stdout=, stderr= and
      stdin= take PIPE, DEVNULL, a file object or a descriptor; stderr= takes
      STDOUT too.
    stdin=PIPE / stdout=PIPE / stderr=PIPE -> file objects on the parent's end
      of each pipe (write/flush/close, readline/read/close): a program driving
      a child line by line. They are unbuffered, so `bufsize=` is accepted and
      changes nothing. Without `text=True` (or universal_newlines=True) they
      are binary (bytes), as in CPython; with it, captured output has its
      line endings translated to \n, as CPython's text mode does.
    SubprocessError, TimeoutExpired, CalledProcessError: CPython's hierarchy.

  cwd=, env=, executable=, preexec_fn=, close_fds= / pass_fds=, restore_signals=,
    start_new_session=, process_group=, user= / group= / extra_groups=, umask=
    and pipesize= do what they do in CPython. startupinfo= and creationflags=
    are of Windows, and a ValueError with any value but the default.

  A redirection this unit cannot perform FAILS at the call
  rather than silently running the child with the parent's own stdout -- the
  difference is visible on a terminal and invisible in a log, which is exactly
  the kind of thing a shim must not paper over. POSIX only: the ESP and wasi
  PALs have no process spawn. }

interface

uses sysutils, platform, pylib;

const
  PIPE    = -1;
  STDOUT  = -2;
  DEVNULL = -3;

type
  { CPython's hierarchy: SubprocessError(Exception), TimeoutExpired and
    CalledProcessError under it. Declared HERE, in the unit the program
    imports: NilPy registers the classes of that unit, and a class in a unit it
    merely uses is not found by `except subprocess.TimeoutExpired:` (measured).
    That is also why pylib comes LAST in the uses clause above: with sysutils
    last, a bare `Exception` is sysutils' class and str(e) renders as an object
    address instead of the message (two classes named Exception). }
  SubprocessError = class(Exception) end;

  { run(timeout=) / communicate(timeout=) ran out of time. str(e) is CPython's
    sentence: "Command '[...]' timed out after 5 seconds". }
  TimeoutExpired = class(SubprocessError)
  public
    cmd: Variant;
    timeout: Variant;
    output: Variant;     { what was captured before the deadline, or None }
    stdout: Variant;     { the same value as output, as in CPython }
    stderr: Variant;
    constructor Create(const cmd, timeout: Variant; const output: Variant = 0; const stderr: Variant = 0);
  end;

  { run(check=True) on a non-zero exit, and check_returncode().
    str(e): "Command '[...]' returned non-zero exit status 3." }
  CalledProcessError = class(SubprocessError)
  public
    returncode: Integer;
    cmd: Variant;
    output: Variant;
    stdout: Variant;
    stderr: Variant;
    constructor Create(const returncode, cmd: Variant; const output: Variant = 0; const stderr: Variant = 0);
  end;

  { what the child does before it becomes the program }
  TSpawnOpts = record
    executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
    pass_fds, user, group, extra_groups, umask, pipesize, process_group: Variant;
  end;

  Popen = class
  public
    pid: Integer;
    returncode: Integer;
    args: Variant;
    { the parent's ends of stdin=PIPE / stdout=PIPE / stderr=PIPE; nil (None)
      otherwise }
    stdin: TPyFile;
    stdout: TPyFile;
    stderr: TPyFile;
    FText: Boolean;
    FEncoding, FErrors: Variant;     { None: utf-8, strict }
    { `Popen(argv, stdout=, stderr=, stdin=, text=, bufsize=, cwd=,
      universal_newlines=)`. argv is a Python LIST. See the unit header for
      what is refused. }
    constructor Create(const args: Variant; const stdout: Variant = 0;
                       const stderr: Variant = 0; const stdin: Variant = 0;
                       const text: Variant = 0; const bufsize: Variant = 0;
                       const cwd: Variant = 0;
                       const universal_newlines: Variant = 0;
                       const shell: Variant = 0; const env: Variant = 0;
                       const encoding: Variant = 0; const errors: Variant = 0;
                       const executable: Variant = 0; const preexec_fn: Variant = 0;
                       const close_fds: Variant = True; const startupinfo: Variant = 0;
                       const creationflags: Variant = 0; const restore_signals: Variant = True;
                       const start_new_session: Variant = 0; const pass_fds: Variant = 0;
                       const user: Variant = -1; const group: Variant = -1;
                       const extra_groups: Variant = 0; const umask: Variant = -1;
                       const pipesize: Variant = -1; const process_group: Variant = -1);
    constructor Create0;
    procedure FStart(const args, stdout, stderr, stdin, text, cwd, shell, env,
                     encoding, errors: Variant; const x: TSpawnOpts);
    { Wait for the child and return its exit status, as CPython's does: the
      exit code, or minus the signal that ended it. timeout= raises
      TimeoutExpired and leaves the child running. }
    function wait(const timeout: Variant = 0): Integer;
    { `with Popen(..) as p:` closes the pipes and waits }
    function __enter__: Popen;
    procedure __exit__(const t: Variant; const v: Variant; const tb: Variant);
    { The exit status if the child has finished, None if it is still running. }
    function poll: Variant;
    { SIGKILL / SIGTERM to the child; reaping it is still wait()'s job }
    procedure kill;
    procedure terminate;
    procedure send_signal(sig: Integer);
    { Read stdout and stderr (whichever are pipes) to their end, then wait for
      the child: (out, err), each None where that stream is not a pipe. Both
      pipes are drained TOGETHER, so a child that fills one while we read the
      other cannot deadlock. timeout= raises TimeoutExpired and leaves the child
      running, as CPython does; run() is the call that kills it. }
    function communicate(const input: Variant = 0; const timeout: Variant = 0): TPyList;
  end;

  CompletedProcess = class
  public
    args: Variant;
    returncode: Integer;
    stdout: Variant;
    stderr: Variant;
    constructor Create(const args, returncode: Variant; const stdout: Variant = 0; const stderr: Variant = 0);
    { CalledProcessError if returncode is not 0 }
    procedure check_returncode;
    function __repr__: AnsiString;
  end;

{ `subprocess.run(argv, ...)` — waits, and hands back a CompletedProcess. cwd
  stays the second parameter because it was the only one before; CPython takes
  all of these by keyword. }
function run(const args: Variant; const cwd: Variant = 0;
             const capture_output: Variant = 0; const stdout: Variant = 0;
             const stderr: Variant = 0; const stdin: Variant = 0;
             const text: Variant = 0; const timeout: Variant = 0;
             const check: Variant = 0;
             const universal_newlines: Variant = 0;
             const input: Variant = 0; const shell: Variant = 0;
             const env: Variant = 0; const encoding: Variant = 0;
             const errors: Variant = 0; const executable: Variant = 0; const preexec_fn: Variant = 0;
             const close_fds: Variant = True; const startupinfo: Variant = 0;
             const creationflags: Variant = 0; const restore_signals: Variant = True;
             const start_new_session: Variant = 0; const pass_fds: Variant = 0;
             const user: Variant = -1; const group: Variant = -1;
             const extra_groups: Variant = 0; const umask: Variant = -1;
             const pipesize: Variant = -1; const process_group: Variant = -1): CompletedProcess;
{ `subprocess.call(argv)` — waits and hands back the status. }
function call(const args: Variant; const stdin: Variant = 0; const stdout: Variant = 0;
              const stderr: Variant = 0; const shell: Variant = 0; const cwd: Variant = 0;
              const timeout: Variant = 0; const env: Variant = 0;
             const text: Variant = 0; const universal_newlines: Variant = 0;
             const encoding: Variant = 0; const errors: Variant = 0; const bufsize: Variant = 0;
             const executable: Variant = 0; const preexec_fn: Variant = 0;
             const close_fds: Variant = True; const startupinfo: Variant = 0;
             const creationflags: Variant = 0; const restore_signals: Variant = True;
             const start_new_session: Variant = 0; const pass_fds: Variant = 0;
             const user: Variant = -1; const group: Variant = -1;
             const extra_groups: Variant = 0; const umask: Variant = -1;
             const pipesize: Variant = -1; const process_group: Variant = -1): Integer;
{ ...and CalledProcessError when it is not 0 }
function check_call(const args: Variant; const stdin: Variant = 0; const stdout: Variant = 0;
                    const stderr: Variant = 0; const shell: Variant = 0; const cwd: Variant = 0;
                    const timeout: Variant = 0; const env: Variant = 0;
             const text: Variant = 0; const universal_newlines: Variant = 0;
             const encoding: Variant = 0; const errors: Variant = 0; const bufsize: Variant = 0;
             const executable: Variant = 0; const preexec_fn: Variant = 0;
             const close_fds: Variant = True; const startupinfo: Variant = 0;
             const creationflags: Variant = 0; const restore_signals: Variant = True;
             const start_new_session: Variant = 0; const pass_fds: Variant = 0;
             const user: Variant = -1; const group: Variant = -1;
             const extra_groups: Variant = 0; const umask: Variant = -1;
             const pipesize: Variant = -1; const process_group: Variant = -1): Integer;
{ What the program wrote to stdout; CalledProcessError on a failure }
function check_output(const args: Variant; const stdin: Variant = 0; const stderr: Variant = 0;
                      const shell: Variant = 0; const cwd: Variant = 0;
                      const timeout: Variant = 0; const universal_newlines: Variant = 0;
                      const text: Variant = 0; const input: Variant = 0;
                      const env: Variant = 0; const encoding: Variant = 0;
                      const errors: Variant = 0; const executable: Variant = 0; const preexec_fn: Variant = 0;
                      const close_fds: Variant = True; const startupinfo: Variant = 0;
                      const creationflags: Variant = 0; const restore_signals: Variant = True;
                      const start_new_session: Variant = 0; const pass_fds: Variant = 0;
                      const user: Variant = -1; const group: Variant = -1;
                      const extra_groups: Variant = 0; const umask: Variant = -1;
                      const pipesize: Variant = -1; const process_group: Variant = -1): Variant;
{ (status, output) of a shell command, stderr merged, one trailing newline off }
function getstatusoutput(const cmd: Variant): TPyList;
function getoutput(const cmd: Variant): Variant;
{ the arguments as one command line, quoted the way Windows' C library reads it }
function list2cmdline(const seq: Variant): AnsiString;
{ os.system(cmd), which PySubOsSystem (compiler/pysub.inc) sends here: the wait
  status, the exit code times 256 }
function _os_system(const cmd: Variant): Integer;

implementation

const
  O_CLOEXEC = 524288;   { 0o2000000; see Popen.Create }
  { STDOUT under a second name: Pascal is case-insensitive, so inside a routine
    with a `stdout` PARAMETER the bare constant is that parameter -- Popen.Create
    compared stderr against the caller's stdout argument and stderr=STDOUT
    silently merged nothing. }
  STDOUT_REDIRECT = STDOUT;
  POLLIN  = 1;
  POLLOUT = 4;
  POLLERR = 8;
  POLLHUP = 16;

type
  TPollFd = record
    fd: LongInt;
    events: SmallInt;
    revents: SmallInt;
  end;

{$ifdef PXX_OS_WINDOWS}
function ResolveProgram(const prog: AnsiString): AnsiString;
var path, dir, cand: AnsiString;
    i, start: Integer;
begin
  Result := prog;
  if prog = '' then pyos_raise_ioerror(2, prog, '');
  { --os=windows: PATH is ';'-separated and holds drive paths, a program may
    be named without its .exe, and a path may use '\' or a drive letter.
    A bare name nothing on PATH supplies is left to CreateProcessW, which
    also searches the program's own directory and the system directories,
    and whose failure comes back as ENOENT. }
  if (Pos('/', prog) > 0) or (Pos('\', prog) > 0) or (Pos(':', prog) > 0) then
  begin
    if PalAccess(PChar(prog), 0) = 0 then Exit;
    if PalAccess(PChar(prog + '.exe'), 0) = 0 then begin Result := prog + '.exe'; Exit; end;
    pyos_raise_ioerror(2, prog, '');
  end;
  path := GetEnvironmentVariable('PATH');
  start := 1;
  for i := 1 to Length(path) + 1 do
    if (i > Length(path)) or (path[i] = ';') then
    begin
      dir := Copy(path, start, i - start);
      start := i + 1;
      if dir = '' then Continue;
      cand := dir + '\' + prog;
      if PalAccess(PChar(cand), 0) = 0 then begin Result := cand; Exit; end;
      if PalAccess(PChar(cand + '.exe'), 0) = 0 then begin Result := cand + '.exe'; Exit; end;
    end;
end;
{$endif}

{ One path by itself, not a list: a str, bytes or an object with __fspath__.
  The method is looked up, never called (os.PathLike's test), through
  PyBindMethOf, which pylib has exported for long: gate.sh's "pinned builds
  live lib/rtl" compiles this unit with the pin, whose pylib (v458) does not
  export PyFindMethByName }
function IsPath(const v: Variant): Boolean;
var found: Boolean;
begin
  Result := pyvartag(v) in [5, 6];
  if not Result and (pyvartag(v) = 7) and (pyvarobj(v) <> nil) then
  begin
    Result := TObject(pyvarobj(v)) is TPyBytes;
    if not Result then
    begin
      PyBindMethOf(pyvarobj(v), '__fspath__', found);
      Result := found;
    end;
  end;
end;

{ The list to run: shell=True hands the text to /bin/sh -c, and a plain string
  without it is the program alone. }
function ArgvOf(const argv, shell, executable: Variant): Variant;
var l, a: TPyList; i: Integer; v: Variant;
begin
  l := TPyList.Create;
  if pyvar_to_bool(shell) then
  begin
    if Given(executable) then v := pyfspath_arg(executable) else v := '/bin/sh';
    l.append(v);
    v := '-c'; l.append(v);
  end;
  if IsPath(argv) then begin v := pyfspath_arg(argv); l.append(v); end
  else
  begin
    a := pylist_v(argv);
    for i := 0 to a.count - 1 do begin v := pyfspath_arg(a.at(i)); l.append(v); end;
    PXXObjRelease(Pointer(a));      { pylist_v hands out a reference }
  end;
  if l.count < 1 then
    raise IndexError.Create('subprocess: the argument list is empty');
  Result := l;
  PXXObjRelease(Pointer(l));
end;

{ Not given is None (tag 0) or the 0 the parameter defaults to -- the facade
  convention across lib/pcl and lib/rtl, and 0 is not a file descriptor any
  caller means here. }
function Given(const v: Variant): Boolean;
begin
  Result := pyvartag(v) <> 0;
  if Result and pyvar_is_inttag(v) then Result := pyvar_to_int(v) <> 0;
end;

function IsConst(const v: Variant; k: Integer): Boolean;
begin
  Result := Given(v) and pyvar_is_inttag(v) and (pyvar_to_int(v) = k);
end;

{ A duplicate, above 2, of the descriptor given by itself or as an object with
  a fileno(); -1 for none. A duplicate because the spawn closes what it has put
  in place, and one file may be both stdout and stderr. }
function FdOf(const v: Variant): Integer;
begin
  Result := -1;
  if not Given(v) then Exit;
  Result := PalFcntl(pyfd_of(v), 1030, 3);          { F_DUPFD_CLOEXEC }
  if Result < 0 then pyos_raise_oserror(-Result);
end;

procedure CheckRedirect(const v: Variant; const which: AnsiString; stdoutOk: Boolean);
begin
  if (not Given(v)) or IsConst(v, DEVNULL) or IsConst(v, PIPE) then Exit;
  if stdoutOk and IsConst(v, STDOUT_REDIRECT) then Exit;
  if pyfd_of(v) >= 0 then Exit;
  raise ValueError.Create('subprocess: ' + which + '= takes PIPE, DEVNULL' +
                          ' (or STDOUT, for stderr), a file or a descriptor');
end;

function WantsDevNull(const v: Variant): Boolean;
begin
  Result := IsConst(v, DEVNULL);
end;

function WantsPipe(const v: Variant): Boolean;
begin
  Result := IsConst(v, PIPE);
end;

{ A file object on one end of a pipe. A write is in the pipe when
  write() returns, which a line-by-line conversation with a child needs. BINARY unless text= (or universal_newlines=) asked for
  str, as in CPython: `p.stdout.readline()` is bytes by default. }
function PipeFile(fd: Integer; p: Popen; reads: Boolean): TPyFile;
begin
  Result := TPyFile.Create;
  Result.FFd := fd;
  Result.FBinary := not p.FText;
  Result.name := fd;
  Result.FNoRead := not reads;
  Result.FNoWrite := reads;
  if reads then Result.mode := 'r' else Result.mode := 'w';
  if p.FText then pyfile_textmode(Result, p.FEncoding, p.FErrors, pynone);
end;

{ cwd= : None / 0 is "where we are". }
function CwdOf(const cwd: Variant): AnsiString;
begin
  Result := '';
  if Given(cwd) then Result := pyfspath_arg(cwd);
end;

{ The status word as CPython reports it: the exit code, or MINUS the signal
  number for a child a signal ended (`p.kill(); p.wait()` is -9). }
function StatusCode(status: Integer): Integer;
begin
  if (status and $7F) <> 0 then Result := -(status and $7F)
  else Result := (status shr 8) and 255;
end;

function MakePipe(var r, w: Integer): Boolean;
var pp: array[0..1] of Integer;
begin
  Result := PalPipe2(pp, O_CLOEXEC) >= 0;
  if Result then begin r := pp[0]; w := pp[1]; end;
end;

type
  LongIntArray = array of LongInt;
  { What a child does before the exec; all of it made before the fork, for the
    child may not take memory: another thread may have held the heap. }
  TChild = record
    Progs: array of AnsiString;      { the files to try, in the order of PATH }
    Dir: AnsiString;
    Argv, Envp: Pointer;
    InR, OutW, ErrW: Integer;        { -1: as the parent's. ErrW -2: fd 1's }
    Fresh, Restore, CloseFds, HasGroups: Boolean;
    Keep, Groups: LongIntArray;
    Mask, PGroup, Uid, Gid: Int64;   { -1: as the parent's }
    PreExec: Variant;
  end;

const
  { where a child failed }
  SP_CHDIR = 1; SP_SETUP = 2; SP_PREEXEC = 3; SP_EXEC = 4;
{$if defined(CPUX86_64)}
  NR_setregid = 114; NR_setreuid = 113; NR_sigaction = 13;
{$elseif defined(CPU_I386) or defined(CPU_ARM32)}
  NR_setregid = 204; NR_setreuid = 203; NR_sigaction = 174;
{$else}
  NR_setregid = 143; NR_setreuid = 145; NR_sigaction = 134;
{$endif}
  NR_close_range = 436;

{ A sequence, not None or the 0 a parameter begins with }
function Listed(const v: Variant): Boolean;
begin
  Result := (pyvartag(v) <> 0) and not pyvar_is_inttag(v);
end;

function IntOr(const v: Variant; none: Int64): Int64;
begin
  if pyvartag(v) = 0 then Result := none else Result := pyvar_to_int(v);
end;

{ The id of a user or a group given by number or by name; -1 for none }
function IdOf(const v: Variant; const what: AnsiString): Int64;
var w, line, t: AnsiString; f: TextFile; p: Integer;
begin
  Result := -1;
  if pyvartag(v) = 0 then Exit;
  if pyvar_is_inttag(v) then
  begin
    Result := pyvar_to_int(v);
    { -1 is what the parameter begins with }
    if Result < -1 then raise ValueError.Create(what + ' ID cannot be negative, got ' + IntToStr(Result));
    Exit;
  end;
  if not (pyvartag(v) in [5, 6]) then
    raise TypeError.Create(what + ' must be a string or an integer, not <class ''' + pytype_name_v(v) + '''>');
  w := v;
  if what = 'User' then AssignFile(f, '/etc/passwd') else AssignFile(f, '/etc/group');
  {$I-}
  Reset(f);
  {$I+}
  if IOResult = 0 then
  begin
    while (Result < 0) and not Eof(f) do
    begin
      ReadLn(f, line);
      { name:x:id: }
      if Copy(line, 1, Length(w) + 1) <> w + ':' then Continue;
      t := Copy(line, Length(w) + 2, Length(line));
      t := Copy(t, Pos(':', t) + 1, Length(t));
      p := Pos(':', t);
      if p > 1 then Result := StrToIntDef(Copy(t, 1, p - 1), -1);
    end;
    CloseFile(f);
  end;
  if Result >= 0 then Exit;
  if what = 'User' then raise KeyError.Create('getpwnam(): name not found: ''' + w + '''');
  raise KeyError.Create('getgrnam(): name not found: ''' + w + '''');
end;

{$ifndef PXX_OS_WINDOWS}
{ The files execvp would try: prog itself when it has a '/', or else prog in
  each directory of PATH, of which an empty one is the current directory. }
procedure Candidates(const prog, path: AnsiString; var c: TChild);
var i, start, n: Integer; dir, list: AnsiString;
begin
  if Pos('/', prog) > 0 then
  begin
    SetLength(c.Progs, 1);
    c.Progs[0] := prog;
    Exit;
  end;
  list := path;
  if list = '' then list := '/bin:/usr/bin';
  n := 1;
  for i := 1 to Length(list) do if list[i] = ':' then Inc(n);
  SetLength(c.Progs, n);
  n := 0;
  start := 1;
  for i := 1 to Length(list) + 1 do
    if (i > Length(list)) or (list[i] = ':') then
    begin
      dir := Copy(list, start, i - start);
      start := i + 1;
      if dir = '' then c.Progs[n] := prog else c.Progs[n] := dir + '/' + prog;
      Inc(n);
    end;
end;

{ The child's half: never comes back. tell is the pipe to the parent, which the
  exec closes. }
procedure ChildRun(var c: TChild; tell: Integer);
var say: array[0..1] of LongInt; act: array[0..15] of Int64; i, r, fd, saved: Integer; x: Variant;

  procedure Failed(stage, err: Integer);
  begin
    say[0] := stage; say[1] := err;
    r := PalWrite(tell, @say[0], 8);
    r := PalExit(127);
  end;

  { above 2, where the three go }
  procedure Lift(var f: Integer);
  begin
    if (f < 0) or (f > 2) then Exit;
    f := PalFcntl(f, 1030, 3);          { F_DUPFD_CLOEXEC }
    if f < 0 then Failed(SP_SETUP, -f);
  end;

  procedure Put(f, at: Integer);
  begin
    if f < 0 then Exit;
    r := PalDup2(f, at);
    if r < 0 then Failed(SP_SETUP, -r);
  end;

begin
  Lift(tell);
  Lift(c.InR); Lift(c.OutW); Lift(c.ErrW);
  Put(c.InR, 0);
  Put(c.OutW, 1);
  if c.ErrW = -2 then Put(1, 2) else Put(c.ErrW, 2);
  if c.Dir <> '' then
  begin
    r := PalChdir(PChar(c.Dir));
    if r < 0 then Failed(SP_CHDIR, -r);
  end;
  if c.Mask >= 0 then r := PalUmask(c.Mask);
  if c.Restore then
  begin
    for i := 0 to 15 do act[i] := 0;                                  { SIG_DFL }
    r := PalRawSyscall(NR_sigaction, 13, NativeInt(@act[0]), 0, 8, 0, 0);   { SIGPIPE }
    r := PalRawSyscall(NR_sigaction, 25, NativeInt(@act[0]), 0, 8, 0, 0);   { SIGXFSZ }
  end;
  if c.Fresh then r := PalSetsid;
  if c.PGroup >= 0 then
  begin
    r := PalSetPgid(0, c.PGroup);
    if r < 0 then Failed(SP_SETUP, -r);
  end;
  if c.HasGroups then
  begin
    if Length(c.Groups) > 0 then r := PalSetGroups(Length(c.Groups), @c.Groups[0]) else r := PalSetGroups(0, nil);
    if r < 0 then Failed(SP_SETUP, -r);
  end;
  if c.Gid >= 0 then
  begin
    r := PalRawSyscall(NR_setregid, c.Gid, c.Gid, 0, 0, 0, 0);
    if r < 0 then Failed(SP_SETUP, -r);
  end;
  if c.Uid >= 0 then
  begin
    r := PalRawSyscall(NR_setreuid, c.Uid, c.Uid, 0, 0, 0, 0);
    if r < 0 then Failed(SP_SETUP, -r);
  end;
  if Given(c.PreExec) then
    try
      x := PyCall0Hook(c.PreExec);
    except
      Failed(SP_PREEXEC, 1);
    end;
  if c.CloseFds then
    { close-on-exec from 3 up; an old kernel has no such call }
    if PalRawSyscall(NR_close_range, 3, $7FFFFFFF, 4, 0, 0, 0) < 0 then
      for fd := 3 to 4095 do
        if PalFcntl(fd, 1, 0) >= 0 then r := PalFcntl(fd, 2, 1);      { F_GETFD, F_SETFD }
  for i := 0 to Length(c.Keep) - 1 do
  begin
    r := PalFcntl(c.Keep[i], 2, 0);
    if r < 0 then Failed(SP_SETUP, -r);
  end;
  saved := 0;
  r := 0;
  for i := 0 to Length(c.Progs) - 1 do
  begin
    r := PalExecve(PChar(c.Progs[i]), c.Argv, c.Envp);
    { ENOENT, ENOTDIR: on to the next }
    if (r <> -2) and (r <> -20) and (saved = 0) then saved := -r;
  end;
  if saved = 0 then saved := -r;
  Failed(SP_EXEC, saved);
end;

{ None for an argument that was not given }
function OrNone(const v: Variant): Variant;
begin
  if pyvar_is_inttag(v) then Result := pynone else Result := v;
end;

{ e.args }
function TwoArgs(const a, b: Variant): Variant;
var l: TPyList;
begin
  l := TPyList.Create;
  l.append(a); l.append(b);
  Result := l;
  PXXObjRelease(Pointer(l));
end;

constructor TimeoutExpired.Create(const cmd, timeout: Variant; const output, stderr: Variant);
begin
  inherited Create('');
  SetArgsV(TwoArgs(cmd, timeout));
  Message := 'Command ''' + pystr_of(cmd) + ''' timed out after ' + pystr_of(timeout) + ' seconds';
  Self.cmd := cmd;
  Self.timeout := timeout;
  Self.output := OrNone(output);
  Self.stdout := Self.output;
  Self.stderr := OrNone(stderr);
end;

{ str() of a signal.Signals }
function SignalText(n: Integer): AnsiString;
const names = 'HUP INT QUIT ILL TRAP ABRT BUS FPE KILL USR1 SEGV USR2 PIPE ALRM TERM STKFLT CHLD CONT STOP TSTP ' +
              'TTIN TTOU URG XCPU XFSZ VTALRM PROF WINCH IO PWR SYS ';
var i, k, at: Integer;
begin
  Result := 'unknown signal ' + IntToStr(n);
  if n = 34 then Result := '<Signals.SIGRTMIN: 34>';
  if n = 64 then Result := '<Signals.SIGRTMAX: 64>';
  k := 1; at := 1;
  for i := 1 to Length(names) do
    if names[i] = ' ' then
    begin
      if k = n then
      begin
        Result := '<Signals.SIG' + Copy(names, at, i - at) + ': ' + IntToStr(n) + '>';
        Exit;
      end;
      Inc(k);
      at := i + 1;
    end;
end;

constructor CalledProcessError.Create(const returncode, cmd: Variant; const output, stderr: Variant);
var n: Int64;
begin
  inherited Create('');
  SetArgsV(TwoArgs(returncode, cmd));
  n := 0;
  if pyvartag(returncode) <> 0 then n := pyvar_to_int(returncode);
  Message := 'Command ''' + pystr_of(cmd) + '''';
  if n < 0 then Message := Message + ' died with ' + SignalText(-n) + '.'
  else Message := Message + ' returned non-zero exit status ' + pystr_of(returncode) + '.';
  Self.returncode := n;
  Self.cmd := cmd;
  Self.output := OrNone(output);
  Self.stdout := Self.output;
  Self.stderr := OrNone(stderr);
end;

{ The pid of the child, which has become the program when this answers; or why
  it has not, and then there is none any more. }
function Spawn(var c: TChild; var stage, why: Integer): Integer;
var r, w, n, st: Integer; say: array[0..1] of LongInt;
begin
  stage := SP_SETUP; why := 0;
  Result := -1;
  if not MakePipe(r, w) then begin why := 24; Exit; end;
  Result := PalFork;
  if Result = 0 then ChildRun(c, w);
  st := PalClose(w);
  if Result < 0 then
  begin
    why := -Result;
    st := PalClose(r);
    Exit;
  end;
  repeat n := PalRead(r, @say[0], 8); until n <> -4;       { EINTR }
  st := PalClose(r);
  if n = 8 then
  begin
    stage := say[0]; why := say[1];
    repeat n := PalWait4(Result, @st, 0, nil); until n <> -4;
    Result := -1;
  end;
end;
{$endif}

function Opts(const executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
              pass_fds, user, group, extra_groups, umask, pipesize, process_group: Variant): TSpawnOpts;
begin
  Result.executable := executable;
  Result.preexec_fn := preexec_fn;
  Result.close_fds := close_fds;
  Result.startupinfo := startupinfo;
  Result.creationflags := creationflags;
  Result.restore_signals := restore_signals;
  Result.start_new_session := start_new_session;
  Result.pass_fds := pass_fds;
  Result.user := user;
  Result.group := group;
  Result.extra_groups := extra_groups;
  Result.umask := umask;
  Result.pipesize := pipesize;
  Result.process_group := process_group;
end;

constructor Popen.Create0;
begin
end;

constructor Popen.Create(const args: Variant; const stdout, stderr, stdin,
                         text, bufsize, cwd, universal_newlines, shell, env,
                         encoding, errors, executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
                         pass_fds, user, group, extra_groups, umask, pipesize, process_group: Variant);
begin
  FStart(args, stdout, stderr, stdin, pyvar_to_bool(text) or pyvar_to_bool(universal_newlines), cwd, shell, env,
         encoding, errors, Opts(executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
                                pass_fds, user, group, extra_groups, umask, pipesize, process_group));
end;

procedure Popen.FStart(const args, stdout, stderr, stdin, text, cwd, shell, env,
                       encoding, errors: Variant; const x: TSpawnOpts);
var l: TPyList; i, devNull, devNullIn, devNullErr, res: Integer;
    inR, inW, outR, outW, errR, errW: Integer;
    prog, dir, path: AnsiString;
{$ifdef PXX_OS_WINDOWS}
    here: AnsiString;
{$endif}
    argvp: array of PChar;
    holds: array of AnsiString;      { keeps each argument alive across the exec }
    envp: Pointer;
    envs: array of AnsiString;
    envPtrs: array of PChar;
    keys: TPyList;
    ed: TPyDict;
    run: Variant;
    c: TChild; stage, why: Integer;
begin
  CheckRedirect(stdout, 'stdout', False);
  CheckRedirect(stderr, 'stderr', True);
  CheckRedirect(stdin, 'stdin', False);
  Self.stdin := nil;
  Self.stdout := nil;
  Self.stderr := nil;
  Self.args := args;
  FText := pyvar_to_bool(text) or (pyvartag(encoding) = 6) or (pyvartag(errors) = 6);
  if pyvartag(encoding) = 6 then FEncoding := encoding else FEncoding := pynone;
  if pyvartag(errors) = 6 then FErrors := errors else FErrors := pynone;
  c.Fresh := pyvar_to_bool(x.start_new_session);
  c.Restore := pyvar_to_bool(x.restore_signals);
  c.CloseFds := pyvar_to_bool(x.close_fds);
  c.PreExec := x.preexec_fn;
  c.Mask := IntOr(x.umask, -1);
  c.PGroup := IntOr(x.process_group, -1);
  c.Uid := IdOf(x.user, 'User');
  c.Gid := IdOf(x.group, 'Group');
  if Given(x.startupinfo) then raise ValueError.Create('startupinfo is only supported on Windows platforms');
  if Given(x.creationflags) then raise ValueError.Create('creationflags is only supported on Windows platforms');
  c.HasGroups := Listed(x.extra_groups);
  if c.HasGroups then
  begin
    if IsPath(x.extra_groups) then raise TypeError.Create('Groups must be a list, not a string');
    l := pylist_v(x.extra_groups);
    SetLength(c.Groups, l.count);
    for i := 0 to l.count - 1 do c.Groups[i] := LongInt(IdOf(l.at(i), 'Group'));
    PXXObjRelease(Pointer(l));
  end;
  if Listed(x.pass_fds) then
  begin
    l := pylist_v(x.pass_fds);
    SetLength(c.Keep, l.count);
    for i := 0 to l.count - 1 do c.Keep[i] := LongInt(pyvar_to_int(l.at(i)));
    if l.count > 0 then c.CloseFds := True;
    PXXObjRelease(Pointer(l));
  end;
{$ifdef PXX_OS_WINDOWS}
  if c.Fresh or c.HasGroups or (Length(c.Keep) > 0) or Given(c.PreExec) or (c.Uid >= 0) or (c.Gid >= 0) or
     (c.Mask >= 0) or (c.PGroup >= 0) then
    raise ValueError.Create('preexec_fn, pass_fds, start_new_session, process_group, user, group, extra_groups' +
                            ' and umask are not supported on Windows platforms');
{$endif}
  run := ArgvOf(args, shell, x.executable);
  l := pylist_v(run);
  if Given(x.executable) then prog := pyfspath_arg(x.executable) else prog := pystr_of(l.at(0));
  if (prog = '') or (Pos(#0, prog) > 0) then
  begin
    PXXObjRelease(Pointer(l));
    if prog = '' then pyos_raise_ioerror(2, prog, '');
    raise ValueError.Create('embedded null byte');
  end;
  { argv[0] is the program itself, as execve wants it, then the arguments,
    then the NULL terminator. }
  SetLength(holds, l.count);
  SetLength(argvp, l.count + 1);
  for i := 0 to l.count - 1 do
  begin
    holds[i] := pystr_of(l.at(i));
    if Pos(#0, holds[i]) > 0 then
    begin
      PXXObjRelease(Pointer(l));
      raise ValueError.Create('embedded null byte');
    end;
    argvp[i] := PChar(holds[i]);
  end;
  argvp[l.count] := nil;
  PXXObjRelease(Pointer(l));
  { The child inherits OUR environment — built in the parent, before vfork, so
    the first-use read of /proc/self/environ does not happen in the child. It
    used to be a hard-coded empty envp, which handed every subprocess `env -i`:
    the child ran with no PATH, HOME or LANG of its own. }
  envp := EnvironmentBlock;
  path := GetEnvironmentVariable('PATH');
  { a program that touched os.environ hands on what it holds now }
  if (pyvartag(env) = 7) or (PyEnvironDict <> nil) then
  begin
    path := '';
    if pyvartag(env) = 7 then ed := pydict_v(env)
    else
    begin
      ed := PyEnvironDict;
      PXXObjRetain(Pointer(ed));            { os.environ itself, released below }
    end;
    keys := ed.keylist;
    SetLength(envs, keys.count);
    SetLength(envPtrs, keys.count + 1);
    for i := 0 to keys.count - 1 do
    begin
      envs[i] := pyfspath_arg(keys.at(i)) + '=' + pyfspath_arg(ed.fetch(keys.at(i)));
      if Copy(envs[i], 1, 5) = 'PATH=' then path := Copy(envs[i], 6, Length(envs[i]));
      envPtrs[i] := PChar(envs[i]);
    end;
    envPtrs[keys.count] := nil;
    envp := @envPtrs[0];
    PXXObjRelease(Pointer(keys));
    PXXObjRelease(Pointer(ed));
  end;
  { PalVforkAndExec3 dup2's the fds it is given onto 0, 1 and 2 and skips the
    ones that are -1, which are inherited. Pipes are made O_CLOEXEC so a LATER
    child does not inherit this one's ends -- otherwise the read side never
    sees EOF while that other child lives. }
  devNull := -1; devNullIn := -1; devNullErr := -1;
  inR := -1; inW := -1; outR := -1; outW := -1; errR := -1; errW := -1;
  if WantsDevNull(stdout) then
  begin
    devNull := PalOpen(PChar('/dev/null'), 1, 0);   { O_WRONLY }
    outW := devNull;
  end
  else if WantsPipe(stdout) then
  begin
    if not MakePipe(outR, outW) then pyos_raise_oserror(24);
  end
  else
  begin
    devNull := FdOf(stdout);
    outW := devNull;
  end;
  if WantsDevNull(stderr) then
  begin
    devNullErr := PalOpen(PChar('/dev/null'), 1, 0);
    errW := devNullErr;
  end
  else if WantsPipe(stderr) then
  begin
    if not MakePipe(errR, errW) then pyos_raise_oserror(24);
  end
  else if IsConst(stderr, STDOUT_REDIRECT) then
    errW := -2                                      { fd 2 := the child's fd 1 }
  else
  begin
    devNullErr := FdOf(stderr);
    errW := devNullErr;
  end;
  if WantsDevNull(stdin) then
  begin
    devNullIn := PalOpen(PChar('/dev/null'), 0, 0);   { O_RDONLY }
    inR := devNullIn;
  end
  else if WantsPipe(stdin) then
  begin
    if not MakePipe(inR, inW) then pyos_raise_oserror(24);
  end
  else
  begin
    devNullIn := FdOf(stdin);
    inR := devNullIn;
  end;
  returncode := -1;
  dir := CwdOf(cwd);
  if IntOr(x.pipesize, -1) > 0 then
  begin
    { F_SETPIPE_SZ }
    if inW >= 0 then res := PalFcntl(inW, 1031, pyvar_to_int(x.pipesize));
    if outR >= 0 then res := PalFcntl(outR, 1031, pyvar_to_int(x.pipesize));
    if errR >= 0 then res := PalFcntl(errR, 1031, pyvar_to_int(x.pipesize));
  end;
{$ifdef PXX_OS_WINDOWS}
  { the PAL's spawn has no directory for the child: the PARENT steps into it
    and back }
  here := '';
  if dir <> '' then
  begin
    here := GetCurrentDir;
    if PalChdir(PChar(dir)) < 0 then pyos_raise_ioerror(2, dir, '');
  end;
  prog := ResolveProgram(prog);
  pid := PalVforkAndExec3(PChar(prog), @argvp[0], envp, inR, inW, outR, outW, errR, errW);
  if here <> '' then res := PalChdir(PChar(here));
  why := 0;
  if pid < 0 then why := -pid;
  stage := SP_EXEC;
{$else}
  c.Dir := dir;
  c.InR := inR; c.OutW := outW; c.ErrW := errW;
  c.Argv := @argvp[0]; c.Envp := envp;
  Candidates(prog, path, c);
  pid := Spawn(c, stage, why);
{$endif}
  if why <> 0 then
  begin
    { the program does not run: nothing stays open }
    if inR >= 0 then res := PalClose(inR);
    if inW >= 0 then res := PalClose(inW);
    if outR >= 0 then res := PalClose(outR);
    if outW >= 0 then res := PalClose(outW);
    if errR >= 0 then res := PalClose(errR);
    if errW >= 0 then res := PalClose(errW);
    if stage = SP_CHDIR then pyos_raise_ioerror(why, dir, '')
    else if stage = SP_EXEC then pyos_raise_ioerror(why, prog, '')
    else if stage = SP_PREEXEC then raise SubprocessError.Create('Exception occurred in preexec_fn.')
    else pyos_raise_oserror(why);
  end;
  { the parent keeps only its own end of each pipe }
  if WantsPipe(stdout) then
  begin
    res := PalClose(outW);
    Self.stdout := PipeFile(outR, Self, True);
  end;
  if WantsPipe(stderr) then
  begin
    res := PalClose(errW);
    Self.stderr := PipeFile(errR, Self, True);
  end;
  if WantsPipe(stdin) then
  begin
    res := PalClose(inR);
    Self.stdin := PipeFile(inW, Self, False);
  end;
  if devNull >= 0 then res := PalClose(devNull);
  if devNullErr >= 0 then res := PalClose(devNullErr);
  if devNullIn >= 0 then res := PalClose(devNullIn);
end;

function ReapBy(p: Popen; deadline: Int64): Boolean; forward;
function DeadlineOf(const timeout: Variant): Int64; forward;
procedure RaiseTimeout(const cmd, timeout: Variant; const outS, errS: AnsiString;
                       outPiped, errPiped: Boolean); forward;

function Popen.__enter__: Popen;
begin
  Result := Self;
end;

procedure Popen.__exit__(const t: Variant; const v: Variant; const tb: Variant);
var r: Integer;
begin
  if stdout <> nil then stdout.close;
  if stderr <> nil then stderr.close;
  if stdin <> nil then stdin.close;
  r := wait(pynone);
end;

procedure Popen.send_signal(sig: Integer);
var r: Integer;
begin
  if (pid > 0) and (returncode = -1) then r := PalKill(pid, sig);
end;

procedure Popen.kill;
begin
  send_signal(9);
end;

procedure Popen.terminate;
begin
  send_signal(15);
end;

function Popen.wait(const timeout: Variant): Integer;
{ wait4 with no options: block until the child ends. }
var status: Integer;
begin
  if pyvartag(timeout) <> 0 then
    if not ReapBy(Self, DeadlineOf(timeout)) then
      RaiseTimeout(args, timeout, '', '', False, False);
  if (pid > 0) and (returncode = -1) then
  begin
    status := 0;
    if PalWait4(pid, @status, 0, nil) > 0 then
      returncode := StatusCode(status);
  end;
  Result := returncode;
end;

{ The exit status if the child has finished, None if it is still running --
  asked of the kernel (WNOHANG), as CPython's poll() does, rather than
  answering from whatever wait() last recorded. }
function Popen.poll: Variant;
var status: Integer;
begin
  if (pid > 0) and (returncode = -1) then
  begin
    status := 0;
    if PalWait4(pid, @status, 1, nil) > 0 then    { WNOHANG }
      returncode := StatusCode(status);
  end;
  if returncode = -1 then Result := pynone else Result := returncode;
end;

{ CPython's text mode reads with universal newlines: \r\n and a lone \r both
  arrive as \n. }
function TranslateNewlines(const s: AnsiString): AnsiString;
var i, n: Integer;
begin
  if Pos(#13, s) = 0 then begin Result := s; Exit; end;
  SetLength(Result, Length(s));
  n := 0;
  i := 1;
  while i <= Length(s) do
  begin
    Inc(n);
    if s[i] = #13 then
    begin
      Result[n] := #10;
      if (i < Length(s)) and (s[i + 1] = #10) then Inc(i);
    end
    else
      Result[n] := s[i];
    Inc(i);
  end;
  SetLength(Result, n);
end;

{ A captured stream as Python sees it: str in text mode, bytes otherwise. }
function Captured(const s: AnsiString; p: Popen): Variant;
var b: TPyBytes; enc, err: AnsiString;
begin
  if not p.FText then begin Result := bytes(s); Exit; end;
  enc := 'utf-8'; err := 'strict';
  if pyvartag(p.FEncoding) <> 0 then enc := pystr_of(p.FEncoding);
  if pyvartag(p.FErrors) <> 0 then err := pystr_of(p.FErrors);
  b := bytes(s);
  try
    Result := TranslateNewlines(b.decode(enc, err));
  finally
    PXXObjRelease(Pointer(b));
  end;
end;

{ The deadline for a timeout= value, as PalMonotonicMillis; -1 for none. }
function DeadlineOf(const timeout: Variant): Int64;
begin
  Result := -1;
  if pyvartag(timeout) = 0 then Exit;
  Result := PalMonotonicMillis + Round(pyvar_to_float(timeout) * 1000.0);
end;

{ Milliseconds left before the deadline, for a poll(): -1 waits forever. }
function MillisLeft(deadline: Int64): Integer;
var left: Int64;
begin
  if deadline < 0 then begin Result := -1; Exit; end;
  left := deadline - PalMonotonicMillis;
  if left < 0 then left := 0;
  if left > 1000000000 then left := 1000000000;
  Result := Integer(left);
end;

{ The captured output rides on the exception as BYTES even under text=True:
  CPython documents that, because a deadline can cut a multi-byte character in
  half. }
procedure RaiseTimeout(const cmd, timeout: Variant; const outS, errS: AnsiString;
                       outPiped, errPiped: Boolean);
var e: TimeoutExpired;
begin
  e := TimeoutExpired.Create(cmd, timeout);
  if outPiped then e.output := bytes(outS) else e.output := pynone;
  e.stdout := e.output;
  if errPiped then e.stderr := bytes(errS) else e.stderr := pynone;
  raise e;
end;

{ Drain whichever of stdout/stderr are pipes until both reach EOF or the
  deadline passes. Both are polled as ONE set, which is what keeps a child
  that writes a lot to stderr from blocking while we wait on stdout. Answers
  False on the deadline. }
{ ...while feeding inS to its stdin, in pieces no pipe that polls writable
  blocks on (PIPE_BUF) }
function Drain(p: Popen; deadline: Int64; const inS: AnsiString; var outS, errS: AnsiString): Boolean;
var fds: array[0..2] of TPollFd;
    which: array[0..2] of Integer;   { 0 = stdout, 1 = stderr, 2 = stdin }
    sent, chunk: Integer;
    buf: array[0..16383] of Byte;
    nf, k, r, old: Integer;
    n: Int64;
    f: TPyFile;
begin
  Result := True;
  sent := 0;
  if (p.stdin <> nil) and (inS = '') then p.stdin.close;
  while True do
  begin
    nf := 0;
    if (p.stdin <> nil) and (p.stdin.FFd >= 0) then
    begin
      fds[nf].fd := p.stdin.FFd; fds[nf].events := POLLOUT; fds[nf].revents := 0;
      which[nf] := 2; Inc(nf);
    end;
    if (p.stdout <> nil) and (p.stdout.FFd >= 0) then
    begin
      fds[nf].fd := p.stdout.FFd; fds[nf].events := POLLIN; fds[nf].revents := 0;
      which[nf] := 0; Inc(nf);
    end;
    if (p.stderr <> nil) and (p.stderr.FFd >= 0) then
    begin
      fds[nf].fd := p.stderr.FFd; fds[nf].events := POLLIN; fds[nf].revents := 0;
      which[nf] := 1; Inc(nf);
    end;
    if nf = 0 then Exit;
    r := PalPollSet(@fds[0], nf, MillisLeft(deadline));
    PalDrainPending;
    if r = -4 then Continue;                      { EINTR }
    if r = 0 then begin Result := False; Exit; end;
    if r < 0 then pyos_raise_oserror(-r);
    for k := 0 to nf - 1 do
      if which[k] = 2 then
      begin
        if fds[k].revents = 0 then Continue;
        { nobody reads it any more: a write would be a SIGPIPE }
        if (fds[k].revents and (POLLERR or POLLHUP)) <> 0 then
        begin
          p.stdin.close;
          Continue;
        end;
        chunk := Length(inS) - sent;
        if chunk > 4096 then chunk := 4096;
        n := PalWrite(fds[k].fd, @inS[sent + 1], chunk);
        if n = -4 then Continue;
        if n > 0 then sent := sent + Integer(n);
        { all of it, or a child that stopped reading (EPIPE), which CPython
          passes over too }
        if (n <= 0) or (sent >= Length(inS)) then p.stdin.close;
      end
      else if (fds[k].revents and (POLLIN or POLLHUP or POLLERR)) <> 0 then
      begin
        if which[k] = 0 then f := p.stdout else f := p.stderr;
        n := PalRead(fds[k].fd, @buf[0], SizeOf(buf));
        if n = -4 then Continue;                  { EINTR }
        if n <= 0 then
          f.close                                 { EOF: FFd goes to -1 }
        else if which[k] = 0 then
        begin
          old := Length(outS);
          SetLength(outS, old + Integer(n));
          Move(buf[0], outS[old + 1], n);
        end
        else
        begin
          old := Length(errS);
          SetLength(errS, old + Integer(n));
          Move(buf[0], errS[old + 1], n);
        end;
      end;
  end;
end;

{ Reap the child by the deadline: WNOHANG polls 10 ms apart, since there is
  no wait-with-timeout syscall. Without a deadline, a plain blocking wait. }
function ReapBy(p: Popen; deadline: Int64): Boolean;
var r: Integer;
begin
  Result := True;
  if deadline < 0 then begin p.wait(pynone); Exit; end;
  while pyvartag(p.poll) = 0 do
  begin
    if MillisLeft(deadline) <= 0 then begin Result := False; Exit; end;
    r := PalNanosleep(0, 10000000);
    PalDrainPending;
  end;
end;

{ input= as the bytes to send }
function InputText(const v: Variant; p: Popen): AnsiString;
var o: TObject; enc, err: AnsiString;
begin
  Result := '';
  if (pyvartag(v) = 6) and ((pyvartag(p.FEncoding) <> 0) or (pyvartag(p.FErrors) <> 0)) then
  begin
    enc := 'utf-8'; err := 'strict';
    if pyvartag(p.FEncoding) <> 0 then enc := pystr_of(p.FEncoding);
    if pyvartag(p.FErrors) <> 0 then err := pystr_of(p.FErrors);
    o := pystr_encode_enc_err(pystr_of(v), enc, err);
    SetLength(Result, TPyBytes(o).FLen);
    if TPyBytes(o).FLen > 0 then Move(PByte(TPyBytes(o).FData)^, Result[1], TPyBytes(o).FLen);
    PXXObjRelease(Pointer(o));
  end
  else if pyvartag(v) = 6 then Result := pystr_of(v)
  else if pyvartag(v) = 7 then
  begin
    o := TObject(pyvarobj(v));
    if not (o is TPyBytes) then
      raise TypeError.Create('a bytes-like object is required, not ''' + pytype_name_v(v) + '''');
    SetLength(Result, TPyBytes(o).FLen);
    if TPyBytes(o).FLen > 0 then Move(PByte(TPyBytes(o).FData)^, Result[1], TPyBytes(o).FLen);
  end;
end;

function Popen.communicate(const input: Variant; const timeout: Variant): TPyList;
var outS, errS: AnsiString; deadline: Int64; l: TPyList; v: Variant; res: Integer;
begin
  outS := ''; errS := '';
  deadline := DeadlineOf(timeout);
  if not Drain(Self, deadline, InputText(input, Self), outS, errS) then
    RaiseTimeout(args, timeout, outS, errS, stdout <> nil, stderr <> nil);
  if not ReapBy(Self, deadline) then
    RaiseTimeout(args, timeout, outS, errS, stdout <> nil, stderr <> nil);
  l := TPyList.Create;
  if stdout <> nil then v := Captured(outS, Self) else v := pynone;
  l.append(v);
  if stderr <> nil then v := Captured(errS, Self) else v := pynone;
  l.append(v);
  l.FKind := PYSEQ_TUPLE;       { not through pylist_mark_tuple: a caller that
                                  does not take the answer has to free it }
  Result := l;
end;

procedure RaiseCalled(code: Integer; const cmd, outV, errV: Variant);
var e: CalledProcessError;
begin
  e := CalledProcessError.Create(code, cmd, outV, errV);
  raise e;
end;

constructor CompletedProcess.Create(const args, returncode: Variant; const stdout, stderr: Variant);
begin
  Self.args := args;
  Self.returncode := pyvar_to_int(returncode);
  if pyvar_is_inttag(stdout) then Self.stdout := pynone else Self.stdout := stdout;
  if pyvar_is_inttag(stderr) then Self.stderr := pynone else Self.stderr := stderr;
end;

function CompletedProcess.__repr__: AnsiString;
begin
  Result := 'CompletedProcess(args=' + pyrepr_of(args) + ', returncode=' + IntToStr(returncode);
  if pyvartag(stdout) <> 0 then Result := Result + ', stdout=' + pyrepr_of(stdout);
  if pyvartag(stderr) <> 0 then Result := Result + ', stderr=' + pyrepr_of(stderr);
  Result := Result + ')';
end;

procedure CompletedProcess.check_returncode;
begin
  if returncode <> 0 then RaiseCalled(returncode, args, stdout, stderr);
end;

function RunWith(const args, cwd, capture_output, stdout, stderr, stdin, text, timeout, check, input, shell, env,
                 encoding, errors: Variant; const x: TSpawnOpts): CompletedProcess;
var p: Popen; o, e, i: Variant; cp: CompletedProcess;
    outS, errS: AnsiString; deadline: Int64; res: Integer; late: Boolean;
begin
  o := stdout; e := stderr;
  if pyvar_to_bool(capture_output) then
  begin
    if Given(stdout) or Given(stderr) then
      raise ValueError.Create('stdout and stderr arguments may not be used with capture_output.');
    o := PIPE; e := PIPE;
  end;
  { every parameter passed EXPLICITLY: an omitted defaulted Variant parameter
    is bug-nilpy-omitted-variant-default-segfaults, and it bites in plain
    Pascal here too }
  i := stdin;
  if (pyvartag(input) = 6) or (pyvartag(input) = 7) then
  begin
    if Given(stdin) then
      raise ValueError.Create('stdin and input arguments may not both be used.');
    i := PIPE;
  end;
  p := Popen.Create0;
  p.FStart(args, o, e, i, text, cwd, shell, env, encoding, errors, x);
  deadline := DeadlineOf(timeout);
  outS := ''; errS := '';
  try
    late := (not Drain(p, deadline, InputText(input, p), outS, errS)) or (not ReapBy(p, deadline));
  except
    { a signal's handler raised }
    p.kill;
    raise;
  end;
  if late then
  begin
    { CPython's run(): kill the child, reap it, then raise }
    p.kill;
    p.wait(pynone);
    if p.stdout <> nil then p.stdout.close;
    if p.stderr <> nil then p.stderr.close;
    RaiseTimeout(args, timeout, outS, errS, p.stdout <> nil, p.stderr <> nil);
  end;
  cp := CompletedProcess.Create(args, 0);
  cp.args := args;
  cp.returncode := p.returncode;
  if p.stdout <> nil then cp.stdout := Captured(outS, p) else cp.stdout := pynone;
  if p.stderr <> nil then cp.stderr := Captured(errS, p) else cp.stderr := pynone;
  { nothing else holds the Popen }
  PXXObjRelease(Pointer(p));
  if pyvar_to_bool(check) then cp.check_returncode;
  Result := cp;
end;

function run(const args: Variant; const cwd, capture_output, stdout, stderr, stdin, text, timeout, check,
             universal_newlines, input, shell, env, encoding, errors,
             executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
             pass_fds, user, group, extra_groups, umask, pipesize, process_group: Variant): CompletedProcess;
begin
  Result := RunWith(args, cwd, capture_output, stdout, stderr, stdin,
                    pyvar_to_bool(text) or pyvar_to_bool(universal_newlines), timeout, check, input, shell, env,
                    encoding, errors,
                    Opts(executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
                      pass_fds, user, group, extra_groups, umask, pipesize, process_group));
end;

function CallWith(const args, stdin, stdout, stderr, shell, cwd, timeout, env, check: Variant;
                  const x: TSpawnOpts): Integer;
var cp: CompletedProcess;
begin
  cp := RunWith(args, cwd, 0, stdout, stderr, stdin, 0, timeout, check, 0, shell, env, 0, 0, x);
  Result := cp.returncode;
  PXXObjRelease(Pointer(cp));
end;

function call(const args: Variant; const stdin, stdout, stderr, shell, cwd, timeout, env,
              text, universal_newlines, encoding, errors, bufsize,
              executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
              pass_fds, user, group, extra_groups, umask, pipesize, process_group: Variant): Integer;
begin
  Result := CallWith(args, stdin, stdout, stderr, shell, cwd, timeout, env, 0,
                Opts(executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
                      pass_fds, user, group, extra_groups, umask, pipesize, process_group));
end;

function check_call(const args: Variant; const stdin, stdout, stderr, shell, cwd, timeout, env,
              text, universal_newlines, encoding, errors, bufsize,
              executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
              pass_fds, user, group, extra_groups, umask, pipesize, process_group: Variant): Integer;
begin
  Result := CallWith(args, stdin, stdout, stderr, shell, cwd, timeout, env, True,
                Opts(executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
                      pass_fds, user, group, extra_groups, umask, pipesize, process_group));
end;

function check_output(const args: Variant; const stdin, stderr, shell, cwd, timeout,
                      universal_newlines, text, input, env, encoding, errors,
                      executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
                      pass_fds, user, group, extra_groups, umask, pipesize, process_group: Variant): Variant;
var cp: CompletedProcess;
begin
  cp := RunWith(args, cwd, 0, PIPE, stderr, stdin, pyvar_to_bool(text) or pyvar_to_bool(universal_newlines), timeout,
                True, input, shell, env, encoding, errors,
                Opts(executable, preexec_fn, close_fds, startupinfo, creationflags, restore_signals, start_new_session,
                      pass_fds, user, group, extra_groups, umask, pipesize, process_group));
  Result := cp.stdout;
  PXXObjRelease(Pointer(cp));
end;

{ the child of a Popen without more words }
function Plain: TSpawnOpts;
begin
  Result := Opts(0, 0, True, 0, 0, True, 0, 0, -1, -1, 0, -1, -1, -1);
end;

function getstatusoutput(const cmd: Variant): TPyList;
var cp: CompletedProcess; s: AnsiString; l: TPyList; v: Variant;
begin
  cp := RunWith(cmd, 0, 0, PIPE, STDOUT_REDIRECT, 0, True, pynone, 0, 0, True, 0, 0, 0, Plain);
  s := pystr_of(cp.stdout);
  v := cp.returncode;
  PXXObjRelease(Pointer(cp));
  if (s <> '') and (s[Length(s)] = #10) then SetLength(s, Length(s) - 1);
  l := TPyList.Create;
  l.append(v);
  v := s; l.append(v);
  Result := pylist_mark_tuple(l);
end;

function getoutput(const cmd: Variant): Variant;
var l: TPyList;
begin
  l := getstatusoutput(cmd);
  Result := l.at(1);
  PXXObjRelease(Pointer(l));
end;

function list2cmdline(const seq: Variant): AnsiString;
var i, k, bs: Integer; l: TPyList; a: AnsiString; q: Boolean;
begin
  Result := '';
  l := pylist_v(seq);
  for i := 0 to l.count - 1 do
  begin
    a := pystr_of(l.at(i));
    if i > 0 then Result := Result + ' ';
    q := (a = '') or (Pos(' ', a) > 0) or (Pos(#9, a) > 0);
    if q then Result := Result + '"';
    bs := 0;
    for k := 1 to Length(a) do
      if a[k] = '\' then Inc(bs)
      else
      begin
        { backslashes count double in front of a quote only }
        if a[k] = '"' then bs := bs * 2 + 1;
        while bs > 0 do begin Result := Result + '\'; Dec(bs); end;
        Result := Result + a[k];
      end;
    if q then bs := bs * 2;
    while bs > 0 do begin Result := Result + '\'; Dec(bs); end;
    if q then Result := Result + '"';
  end;
  PXXObjRelease(Pointer(l));
end;

function _os_system(const cmd: Variant): Integer;
begin
  Result := CallWith(cmd, 0, 0, 0, True, 0, pynone, 0, 0, Plain);
  if Result < 0 then Result := -Result else Result := Result * 256;
end;

end.
