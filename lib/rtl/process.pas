{ SPDX-License-Identifier: Zlib }
unit process;
{ Running other programs, FPC's unit on fork and execve. What belongs to a
  window (its size, colours, title) is kept and has no effect.
  feature-p-process-and-pipes }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils, Types, BaseUnix, pipes;

type
  TProcessOption = (poRunSuspended, poWaitOnExit, poUsePipes, poStderrToOutPut, poNoConsole, poNewConsole,
    poDefaultErrorMode, poNewProcessGroup, poDebugProcess, poDebugOnlyThisProcess, poDetached, poPassInput,
    poRunIdle);
  TShowWindowOptions = (swoNone, swoHIDE, swoMaximize, swoMinimize, swoRestore, swoShow, swoShowDefault,
    swoShowMaximized, swoShowMinimized, swoshowMinNOActive, swoShowNA, swoShowNoActivate, swoShowNormal);
  TStartupOption = (suoUseShowWindow, suoUseSize, suoUsePosition, suoUseCountChars, suoUseFillAttribute);
  TProcessPriority = (ppHigh, ppIdle, ppNormal, ppRealTime, ppBelowNormal, ppAboveNormal);
  TProcessOptions = set of TProcessOption;
  TStartupOptions = set of TStartupOption;
  TRunCommandEventCode = (RunCommandIdle, RunCommandReadOutputString, RunCommandReadOutputStream,
    RunCommandFinished, RunCommandException);
  TRunCommandEventCodeSet = set of TRunCommandEventCode;
  TOnRunCommandEvent = procedure(Sender, Context: TObject; Status: TRunCommandEventCode; const Message: string) of object;
  EProcess = class(Exception);
  TProcessForkEvent = procedure(Sender: TObject) of object;

  TProcessChar = Char;
  TProcessString = string;
  TProcessStrings = TStrings;
  TProcessStringList = TStringList;

  TProcess = class(TComponent)
  private
    FOnRunCommandEvent: TOnRunCommandEvent;
    FOptions: TProcessOptions;
    FRunCommandSleepTime: Integer;
    FStartupOptions: TStartupOptions;
    FApplicationName, FConsoleTitle, FCommandLine, FCurrentDirectory, FDesktop, FExecutable, FXTermProgram: string;
    FEnvironment, FParameters: TProcessStrings;
    FShowWindow: TShowWindowOptions;
    FInheritHandles: Boolean;
    FForkEvent: TProcessForkEvent;
    FPriority: TProcessPriority;
    FWinSize: array[0..6] of Cardinal;
    FPipeBufferSize: Cardinal;
    function GetWinSize(i: Integer): Cardinal;
    procedure SetWinSize(i: Integer; v: Cardinal);
    function GetWindowRect: TRect;
    procedure SetWindowRect(v: TRect);
    function GetExitStatus: Integer;
    function GetExitCode: Integer;
    function GetRunning: Boolean;
    function PeekExitStatus(Wait: Boolean): Boolean;
    procedure SetActive(const v: Boolean);
    procedure SetEnvironment(const v: TProcessStrings);
    procedure SetParameters(const v: TProcessStrings);
    procedure SetShowWindow(v: TShowWindowOptions);
    function CommandArgs(out Exe: string): TStringArray;
  protected
    FRunning: Boolean;
    FExitCode: Cardinal;
    FStatus: Integer;      { the status word }
    FInputStream: TOutputPipeStream;
    FOutputStream: TInputPipeStream;
    FStderrStream: TInputPipeStream;
    FProcessID: Integer;
    procedure CloseProcessHandles; virtual;
    procedure CreateStreams(InHandle, OutHandle, ErrHandle: LongInt); virtual;
  public
    constructor Create(AOwner: TComponent); override;
    destructor Destroy; override;
    procedure Execute; virtual;
    procedure CloseInput; virtual;
    procedure CloseOutput; virtual;
    procedure CloseStderr; virtual;
    function Resume: Integer; virtual;
    function Suspend: Integer; virtual;
    function Terminate(AExitCode: Integer): Boolean; virtual;
    function WaitOnExit: Boolean; overload;
    function WaitOnExit(Timeout: DWord): Boolean; overload;
    function ReadInputStream(p: TInputPipeStream; var BytesRead: Integer; var DataLength: Integer; var Data: string; MaxLoops: Integer = 10): Boolean; virtual; overload;
    function ReadInputStream(p: TInputPipeStream; Data: TStream; MaxLoops: Integer = 10): Boolean; virtual; overload;
    function RunCommandLoop(out outputstring: string; out stderrstring: string; out anexitstatus: Integer): Integer; virtual;
    property WindowRect: TRect read GetWindowRect write SetWindowRect;
    property Handle: Integer read FProcessID;
    property ProcessHandle: Integer read FProcessID;
    property ThreadHandle: Integer read FProcessID;
    property ProcessID: Integer read FProcessID;
    property ThreadID: Integer read FProcessID;
    property Input: TOutputPipeStream read FInputStream;
    property Output: TInputPipeStream read FOutputStream;
    property Stderr: TInputPipeStream read FStderrStream;
    { After WaitOnExit: what the program returned, or minus the signal that ended
      it. Seen by Running alone: the status word of waitpid, so 768 for 3. As in
      FPC. ExitCode is what the program returned in either case (FPC gives 0
      after a wait). }
    property ExitStatus: Integer read GetExitStatus;
    property ExitCode: Integer read GetExitCode;
    property InheritHandles: Boolean read FInheritHandles write FInheritHandles;
    property OnRunCommandEvent: TOnRunCommandEvent read FOnRunCommandEvent write FOnRunCommandEvent;
    property RunCommandSleepTime: Integer read FRunCommandSleepTime write FRunCommandSleepTime;
    property OnForkEvent: TProcessForkEvent read FForkEvent write FForkEvent;
  published
    property PipeBufferSize: Cardinal read FPipeBufferSize write FPipeBufferSize default 1024;
    property Active: Boolean read GetRunning write SetActive;
    property ApplicationName: string read FApplicationName write FApplicationName;
    property CommandLine: string read FCommandLine write FCommandLine;
    property Executable: string read FExecutable write FExecutable;
    property Parameters: TProcessStrings read FParameters write SetParameters;
    property ConsoleTitle: string read FConsoleTitle write FConsoleTitle;
    property CurrentDirectory: string read FCurrentDirectory write FCurrentDirectory;
    property Desktop: string read FDesktop write FDesktop;
    property Environment: TProcessStrings read FEnvironment write SetEnvironment;
    property Options: TProcessOptions read FOptions write FOptions;
    property Priority: TProcessPriority read FPriority write FPriority;
    property StartupOptions: TStartupOptions read FStartupOptions write FStartupOptions;
    property Running: Boolean read GetRunning;
    property ShowWindow: TShowWindowOptions read FShowWindow write SetShowWindow;
    property WindowColumns: Cardinal index 0 read GetWinSize write SetWinSize;
    property WindowHeight: Cardinal index 1 read GetWinSize write SetWinSize;
    property WindowLeft: Cardinal index 2 read GetWinSize write SetWinSize;
    property WindowRows: Cardinal index 3 read GetWinSize write SetWinSize;
    property WindowTop: Cardinal index 4 read GetWinSize write SetWinSize;
    property WindowWidth: Cardinal index 5 read GetWinSize write SetWinSize;
    property FillAttribute: Cardinal index 6 read GetWinSize write SetWinSize;
    property XTermProgram: string read FXTermProgram write FXTermProgram;
  end;
  TProcessClass = class of TProcess;

procedure CommandToList(S: TProcessString; List: TProcessStrings);

function RunCommandInDir(const curdir, exename: TProcessString; const commands: array of TProcessString; out outputstring: string; out exitstatus: Integer; Options: TProcessOptions = []; SWOptions: TShowWindowOptions = swoNone): Integer; overload;
function RunCommandInDir(const curdir, exename: TProcessString; const commands: array of TProcessString; out outputstring: string; Options: TProcessOptions = []; SWOptions: TShowWindowOptions = swoNone): Boolean; overload;
function RunCommand(const exename: TProcessString; const commands: array of TProcessString; out outputstring: string; Options: TProcessOptions = []; SWOptions: TShowWindowOptions = swoNone): Boolean; overload;
function RunCommandInDir(const curdir, cmdline: TProcessString; out outputstring: string): Boolean; overload;
function RunCommand(const cmdline: TProcessString; out outputstring: string): Boolean; overload;

var
  DefaultTProcess: TProcessClass = TProcess;

implementation

const
  SNoCommandLine = 'Cannot execute empty command-line';
  SErrNoSuchProgram = 'Executable not found: "%s"';
  SErrCannotFork = 'Failed to Fork process';
  SErrCannotCreatePipes = 'Failed to create pipes';
  { taken out of what RunCommand is given: it needs both pipes, and waits itself }
  RunCommandMinusOptions = [poRunSuspended, poWaitOnExit];

procedure CommandToList(S: TProcessString; List: TProcessStrings);
{ the words of a command line; quotes of either kind hold a word together and are
  taken off a word that starts with one }
var i, first: Integer; q: Char;
begin
  i := 1;
  while i <= Length(S) do
  begin
    while (i <= Length(S)) and (S[i] in [#9, #10, #13, ' ']) do Inc(i);
    first := i;
    q := #0;
    while (i <= Length(S)) and ((q <> #0) or not (S[i] in [#9, #10, #13, ' '])) do
    begin
      if q = #0 then
      begin
        if S[i] in ['"', ''''] then q := S[i];
      end
      else if S[i] = q then q := #0;
      Inc(i);
    end;
    if i = first then Exit;
    if (S[first] in ['"', '''']) and (i - first > 1) and (S[i - 1] = S[first]) then
    begin
      if i - first > 2 then List.Add(Copy(S, first + 1, i - first - 2));
    end
    else
      List.Add(Copy(S, first, i - first));
  end;
end;

constructor TProcess.Create(AOwner: TComponent);
begin
  inherited Create(AOwner);
  FPriority := ppNormal;
  FShowWindow := swoNone;
  FInheritHandles := True;
  FPipeBufferSize := 1024;
  FRunCommandSleepTime := 100;
  FEnvironment := TProcessStringList.Create;
  FParameters := TProcessStringList.Create;
end;

destructor TProcess.Destroy;
begin
  CloseInput;
  CloseOutput;
  CloseStderr;
  CloseProcessHandles;
  FParameters.Free;
  FEnvironment.Free;
  inherited Destroy;
end;

procedure TProcess.CloseProcessHandles;
begin
end;

procedure TProcess.CloseInput;
begin
  FreeAndNil(FInputStream);
end;

procedure TProcess.CloseOutput;
begin
  if FStderrStream = FOutputStream then FStderrStream := nil;
  FreeAndNil(FOutputStream);
end;

procedure TProcess.CloseStderr;
begin
  if FStderrStream <> FOutputStream then FStderrStream.Free;
  FStderrStream := nil;
end;

procedure TProcess.CreateStreams(InHandle, OutHandle, ErrHandle: LongInt);
begin
  CloseInput;
  CloseStderr;
  CloseOutput;
  if InHandle >= 0 then FInputStream := TOutputPipeStream.Create(InHandle);
  FOutputStream := TInputPipeStream.Create(OutHandle);
  if ErrHandle >= 0 then FStderrStream := TInputPipeStream.Create(ErrHandle);
end;

function TProcess.CommandArgs(out Exe: string): TStringArray;
{ the program, by its path, and its argument vector }
var l: TStringList; i: Integer;
begin
  Result := nil;
  l := TStringList.Create;
  try
    if FExecutable <> '' then
    begin
      l.Add(FExecutable);
      l.AddStrings(FParameters);
    end
    else if FCommandLine <> '' then CommandToList(FCommandLine, l)
    else if FApplicationName <> '' then l.Add(FApplicationName);
    if l.Count = 0 then raise EProcess.Create(SNoCommandLine);
    if FExecutable <> '' then Exe := FExecutable
    else if FApplicationName <> '' then Exe := FApplicationName
    else Exe := l[0];
    SetLength(Result, l.Count);
    for i := 0 to l.Count - 1 do Result[i] := l[i];
  finally
    l.Free;
  end;
  if (Pos('/', Exe) = 0) and not FileExists(Exe) then
  begin
    Exe := FileSearch(Exe, GetEnvironmentVariable('PATH'));
    if Exe = '' then raise EProcess.CreateFmt(SErrNoSuchProgram, [Result[0]]);
  end;
  if not FileExists(Exe) then raise EProcess.CreateFmt(SErrNoSuchProgram, [Exe]);
  if (Pos('/', Exe) = 0) then Exe := './' + Exe;
end;

procedure TProcess.Execute;
var
  exe: string;
  args, env: TStringArray;
  argv, envp: array of PChar;
  i, pid, nul: Integer;
  hi, ho, he, ci, co, ce: THandle;
  usePipes, errToOut: Boolean;
begin
  args := CommandArgs(exe);
  SetLength(argv, Length(args) + 1);
  for i := 0 to High(args) do argv[i] := PChar(args[i]);
  argv[Length(args)] := nil;
  if FEnvironment.Count > 0 then
  begin
    SetLength(env, FEnvironment.Count);
    for i := 0 to High(env) do env[i] := FEnvironment[i];
  end
  else
  begin
    SetLength(env, GetEnvironmentVariableCount);
    for i := 0 to High(env) do env[i] := GetEnvironmentString(i + 1);
  end;
  SetLength(envp, Length(env) + 1);
  for i := 0 to High(env) do envp[i] := PChar(env[i]);
  envp[Length(env)] := nil;

  hi := -1; ho := -1; he := -1; ci := -1; co := -1; ce := -1;
  usePipes := poUsePipes in FOptions;
  errToOut := poStderrToOutPut in FOptions;
  if usePipes then
  begin
    if not CreatePipeHandles(ho, co, FPipeBufferSize) then raise EProcess.Create(SErrCannotCreatePipes);
    if not (poPassInput in FOptions) then
      if not CreatePipeHandles(ci, hi, FPipeBufferSize) then raise EProcess.Create(SErrCannotCreatePipes);
    if not errToOut then
      if not CreatePipeHandles(he, ce, FPipeBufferSize) then raise EProcess.Create(SErrCannotCreatePipes);
  end;
  Flush(System.Output);
  pid := fpFork;
  if pid = 0 then
  begin
    { the child: system calls only, up to the new program }
    if (poNewProcessGroup in FOptions) then fpSetPgid(0, 0);
    if FCurrentDirectory <> '' then fpChdir(FCurrentDirectory);
    if usePipes then
    begin
      if ci >= 0 then fpDup2(ci, 0);
      fpDup2(co, 1);
      if errToOut then fpDup2(co, 2) else fpDup2(ce, 2);
    end
    else if poNoConsole in FOptions then
    begin
      nul := fpOpen('/dev/null', O_RDWR);
      if nul >= 0 then
      begin
        fpDup2(nul, 0);
        fpDup2(nul, 1);
        fpDup2(nul, 2);
      end;
    end
    else if errToOut then fpDup2(1, 2);
    if Assigned(FForkEvent) then FForkEvent(Self);
    if poRunSuspended in FOptions then fpKill(fpGetPid, SIGSTOP);
    fpExecve(exe, @argv[0], @envp[0]);
    fpExit(127);
  end;
  if ci >= 0 then fpClose(ci);
  if co >= 0 then fpClose(co);
  if ce >= 0 then fpClose(ce);
  if pid < 0 then
  begin
    if hi >= 0 then fpClose(hi);
    if ho >= 0 then fpClose(ho);
    if he >= 0 then fpClose(he);
    raise EProcess.Create(SErrCannotFork);
  end;
  FProcessID := pid;
  FExitCode := 0;
  FStatus := 0;
  FRunning := True;
  if usePipes then CreateStreams(hi, ho, he);
  if (poWaitOnExit in FOptions) and not (poRunSuspended in FOptions) then WaitOnExit;
end;

function TProcess.PeekExitStatus(Wait: Boolean): Boolean;
{ True: the program has ended }
var st: cint; r: TPid;
begin
  Result := not FRunning;
  if Result then Exit;
  st := 0;
  repeat
    if Wait then r := fpWaitpid(FProcessID, st, 0) else r := fpWaitpid(FProcessID, st, WNOHANG);
  until (r >= 0) or (fpGetErrno <> ESysEINTR);
  if r = 0 then Exit;
  if r = FProcessID then FStatus := st else FStatus := -1;
  FExitCode := Cardinal(FStatus);
  if Wait and (r = FProcessID) then
    if wIfExited(st) then FExitCode := wExitStatus(st) else FExitCode := Cardinal(-wTermSig(st));
  FRunning := False;
  Result := True;
end;

function TProcess.GetRunning: Boolean;
begin
  Result := FRunning and not PeekExitStatus(False);
end;

function TProcess.GetExitStatus: Integer;
begin
  GetRunning;
  Result := Integer(FExitCode);
end;

function TProcess.GetExitCode: Integer;
begin
  if not GetRunning and wIfExited(FStatus) then Result := wExitStatus(FStatus)
  else Result := 0;
end;

function TProcess.WaitOnExit: Boolean;
begin
  Result := PeekExitStatus(True) and (FStatus <> -1);
end;

function TProcess.WaitOnExit(Timeout: DWord): Boolean;
var till: QWord;
begin
  till := GetTickCount64 + Timeout;
  while GetRunning do
  begin
    if GetTickCount64 >= till then Exit(False);
    Sleep(1);
  end;
  Result := True;
end;

function TProcess.Resume: Integer;
begin
  Result := fpKill(FProcessID, SIGCONT);
end;

function TProcess.Suspend: Integer;
begin
  Result := fpKill(FProcessID, SIGSTOP);
end;

function TProcess.Terminate(AExitCode: Integer): Boolean;
begin
  Result := fpKill(FProcessID, SIGTERM) = 0;
  if Result and GetRunning then
    if not WaitOnExit(100) then Result := fpKill(FProcessID, SIGKILL) = 0;
  WaitOnExit;
  if wIfSignaled(FStatus) then FExitCode := Cardinal(-wTermSig(FStatus));
end;

procedure TProcess.SetActive(const v: Boolean);
begin
  if v = GetRunning then Exit;
  if v then Execute else Terminate(0);
end;

procedure TProcess.SetEnvironment(const v: TProcessStrings);
begin
  FEnvironment.Assign(v);
end;

procedure TProcess.SetParameters(const v: TProcessStrings);
begin
  FParameters.Assign(v);
end;

procedure TProcess.SetShowWindow(v: TShowWindowOptions);
begin
  FShowWindow := v;
  if v <> swoNone then Include(FStartupOptions, suoUseShowWindow);
end;

function TProcess.GetWinSize(i: Integer): Cardinal;
begin
  Result := FWinSize[i];
end;

procedure TProcess.SetWinSize(i: Integer; v: Cardinal);
begin
  FWinSize[i] := v;
end;

function TProcess.GetWindowRect: TRect;
begin
  Result := Bounds(FWinSize[2], FWinSize[4], FWinSize[5], FWinSize[1]);
end;

procedure TProcess.SetWindowRect(v: TRect);
begin
  FWinSize[2] := v.Left;
  FWinSize[4] := v.Top;
  FWinSize[5] := v.Right - v.Left;
  FWinSize[1] := v.Bottom - v.Top;
end;

function TProcess.ReadInputStream(p: TInputPipeStream; var BytesRead: Integer; var DataLength: Integer; var Data: string; MaxLoops: Integer): Boolean;
{ adds what is there to Data, whose first BytesRead bytes hold text }
var n, got: Integer;
begin
  Result := False;
  if p = nil then Exit;
  n := p.NumBytesAvailable;
  while (n > 0) and (MaxLoops > 0) do
  begin
    if BytesRead + n > DataLength then
    begin
      DataLength := (BytesRead + n) * 2;
      SetLength(Data, DataLength);
    end;
    got := p.Read(Data[BytesRead + 1], n);
    if got <= 0 then Break;
    BytesRead := BytesRead + got;
    Result := True;
    Dec(MaxLoops);
    n := p.NumBytesAvailable;
  end;
end;

function TProcess.ReadInputStream(p: TInputPipeStream; Data: TStream; MaxLoops: Integer): Boolean;
var n: Integer; b: array[0..4095] of Byte;
begin
  Result := False;
  if p = nil then Exit;
  while (p.NumBytesAvailable > 0) and (MaxLoops > 0) do
  begin
    n := p.Read(b, SizeOf(b));
    if n <= 0 then Break;
    Data.WriteBuffer(b, n);
    Result := True;
    Dec(MaxLoops);
  end;
end;

function TProcess.RunCommandLoop(out outputstring: string; out stderrstring: string; out anexitstatus: Integer): Integer;
{ Reads both pipes until the program closes them; 0, or -1 after an exception }
var
  p: array[0..1] of TPollFd;
  s: array[0..1] of TInputPipeStream;
  txt: array[0..1] of string;
  used: array[0..1] of Integer;
  i, n, open: Integer;
begin
  Result := -1;
  outputstring := '';
  stderrstring := '';
  anexitstatus := -1;
  try
    Options := Options + [poUsePipes] - RunCommandMinusOptions;
    Execute;
    CloseInput;
    s[0] := FOutputStream;
    s[1] := FStderrStream;
    open := 0;
    for i := 0 to 1 do
    begin
      txt[i] := '';
      used[i] := 0;
      p[i].fd := -1;
      p[i].events := POLLIN;
      if s[i] <> nil then begin p[i].fd := s[i].Handle; Inc(open); end;
    end;
    while open > 0 do
    begin
      p[0].revents := 0;
      p[1].revents := 0;
      n := fpPoll(@p[0], 2, FRunCommandSleepTime);
      if n = 0 then
      begin
        if Assigned(FOnRunCommandEvent) then FOnRunCommandEvent(Self, nil, RunCommandIdle, '');
        { a child of the program may hold the pipe: its own end is enough }
        if not Running and (FOutputStream.NumBytesAvailable = 0) then Break;
        Continue;
      end;
      for i := 0 to 1 do
        if (p[i].fd >= 0) and (p[i].revents <> 0) then
        begin
          if used[i] + 4096 > Length(txt[i]) then SetLength(txt[i], used[i] * 2 + 8192);
          n := s[i].Read(txt[i][used[i] + 1], 4096);
          if n <= 0 then
          begin
            p[i].fd := -1;
            Dec(open);
            Continue;
          end;
          used[i] := used[i] + n;
          if Assigned(FOnRunCommandEvent) then
            FOnRunCommandEvent(Self, nil, RunCommandReadOutputString, Copy(txt[i], used[i] - n + 1, n));
        end;
    end;
    WaitOnExit;
    for i := 0 to 1 do SetLength(txt[i], used[i]);
    outputstring := txt[0];
    stderrstring := txt[1];
    anexitstatus := FStatus;
    Result := 0;
    if Assigned(FOnRunCommandEvent) then FOnRunCommandEvent(Self, nil, RunCommandFinished, '');
  except
    on e: Exception do
      if Assigned(FOnRunCommandEvent) then FOnRunCommandEvent(Self, nil, RunCommandException, e.Message);
  end;
end;

function RunCommandInDir(const curdir, exename: TProcessString; const commands: array of TProcessString; out outputstring: string; out exitstatus: Integer; Options: TProcessOptions; SWOptions: TShowWindowOptions): Integer;
var p: TProcess; i: Integer; err: string;
begin
  p := DefaultTProcess.Create(nil);
  try
    p.Options := Options;
    p.ShowWindow := SWOptions;
    p.Executable := exename;
    p.CurrentDirectory := curdir;
    for i := Low(commands) to High(commands) do p.Parameters.Add(commands[i]);
    Result := p.RunCommandLoop(outputstring, err, exitstatus);
  finally
    p.Free;
  end;
end;

function RunCommandInDir(const curdir, exename: TProcessString; const commands: array of TProcessString; out outputstring: string; Options: TProcessOptions; SWOptions: TShowWindowOptions): Boolean;
var p: TProcess; i, st: Integer; err: string;
begin
  p := DefaultTProcess.Create(nil);
  try
    p.Options := Options;
    p.ShowWindow := SWOptions;
    p.Executable := exename;
    p.CurrentDirectory := curdir;
    for i := Low(commands) to High(commands) do p.Parameters.Add(commands[i]);
    Result := (p.RunCommandLoop(outputstring, err, st) = 0) and (st = 0);
  finally
    p.Free;
  end;
end;

function RunCommand(const exename: TProcessString; const commands: array of TProcessString; out outputstring: string; Options: TProcessOptions; SWOptions: TShowWindowOptions): Boolean;
var p: TProcess; i, st: Integer; err: string;
begin
  p := DefaultTProcess.Create(nil);
  try
    p.Options := Options;
    p.ShowWindow := SWOptions;
    p.Executable := exename;
    for i := Low(commands) to High(commands) do p.Parameters.Add(commands[i]);
    Result := (p.RunCommandLoop(outputstring, err, st) = 0) and (st = 0);
  finally
    p.Free;
  end;
end;

function RunCommandInDir(const curdir, cmdline: TProcessString; out outputstring: string): Boolean;
var p: TProcess; st: Integer; err: string;
begin
  p := DefaultTProcess.Create(nil);
  try
    p.CommandLine := cmdline;
    p.CurrentDirectory := curdir;
    Result := (p.RunCommandLoop(outputstring, err, st) = 0) and (st = 0);
  finally
    p.Free;
  end;
end;

function RunCommand(const cmdline: TProcessString; out outputstring: string): Boolean;
begin
  Result := RunCommandInDir('', cmdline, outputstring);
end;

end.
