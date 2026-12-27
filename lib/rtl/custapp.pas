{ SPDX-License-Identifier: Zlib }
unit custapp;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ TCustomApplication: the main loop, the command line and the environment of a
  console program, as FPC's CustApp has them. Own code; names, messages and
  results are fpc's, checked against it. Where fpc reads past the end of the
  option list (`-fval` with `f:`), only the first message is given.

  Not here: the SingleInstance properties (they need a unit of their own). }

interface

uses SysUtils, Classes;

type
  TExceptionEvent = procedure(Sender: TObject; E: Exception) of object;
  TEventLogTypes = set of TEventType;

  TCustomApplication = class(TComponent)
  private
    FEventLogFilter: TEventLogTypes;
    FOnException: TExceptionEvent;
    FTerminated: Boolean;
    FHelpFile: string;
    FTitle: string;
    FOptionChar: Char;
    FCaseSensitiveOptions: Boolean;
    FStopOnException: Boolean;
    FExceptionExitCode: Integer;
    function GetEnvironmentVar(VarName: string): string;
    function GetExeName: string;
    function GetLocation: string;
    function SameOption(const A, B: string): Boolean;
    function OptionKind(const nm: string; const Known: array of string): Integer;
    function Check(const ShortOptions: string; const Longopts: array of string; Opts, NonOpts: TStrings; AllErrors: Boolean): string;
  protected
    function GetOptionAtIndex(AIndex: Integer; IsLong: Boolean): string;
    procedure SetTitle(const AValue: string); virtual;
    function GetConsoleApplication: Boolean; virtual;
    procedure DoRun; virtual;
    function GetParams(Index: Integer): string; virtual;
    function GetParamCount: Integer; virtual;
    procedure DoLog(EventType: TEventType; const Msg: string); virtual;
  public
    constructor Create(AOwner: TComponent); override;
    procedure HandleException(Sender: TObject); virtual;
    procedure Initialize; virtual;
    procedure Run;
    procedure ShowException(E: Exception); virtual;
    procedure Terminate; virtual; overload;
    procedure Terminate(AExitCode: Integer); virtual; overload;
    function FindOptionIndex(const S: string; var Longopt: Boolean; StartAt: Integer = -1): Integer;
    function GetOptionValue(const S: string): string; overload;
    function GetOptionValue(const C: Char; const S: string): string; overload;
    function GetOptionValues(const C: Char; const S: string): TStringArray;
    function HasOption(const S: string): Boolean; overload;
    function HasOption(const C: Char; const S: string): Boolean; overload;
    function CheckOptions(const ShortOptions: string; const Longopts: TStrings; Opts, NonOpts: TStrings; AllErrors: Boolean = False): string; overload;
    function CheckOptions(const ShortOptions: string; const Longopts: array of string; Opts, NonOpts: TStrings; AllErrors: Boolean = False): string; overload;
    function CheckOptions(const ShortOptions: string; const Longopts: TStrings; AllErrors: Boolean = False): string; overload;
    function CheckOptions(const ShortOptions: string; const LongOpts: array of string; AllErrors: Boolean = False): string; overload;
    function CheckOptions(const ShortOptions: string; const LongOpts: string; AllErrors: Boolean = False): string; overload;
    function GetNonOptions(const ShortOptions: string; const Longopts: array of string): TStringArray; overload;
    procedure GetNonOptions(const ShortOptions: string; const Longopts: array of string; NonOptions: TStrings); overload;
    procedure GetEnvironmentList(List: TStrings; NamesOnly: Boolean); overload;
    procedure GetEnvironmentList(List: TStrings); overload;
    procedure Log(EventType: TEventType; const Msg: string); overload;
    procedure Log(EventType: TEventType; const Fmt: string; const Args: array of const); overload;
    property ExeName: string read GetExeName;
    property HelpFile: string read FHelpFile write FHelpFile;
    property Terminated: Boolean read FTerminated;
    property Title: string read FTitle write SetTitle;
    property OnException: TExceptionEvent read FOnException write FOnException;
    property ConsoleApplication: Boolean read GetConsoleApplication;
    property Location: string read GetLocation;
    property Params[Index: Integer]: string read GetParams;
    property ParamCount: Integer read GetParamCount;
    property EnvironmentVariable[envName: string]: string read GetEnvironmentVar;
    property OptionChar: Char read FOptionChar write FOptionChar;
    property CaseSensitiveOptions: Boolean read FCaseSensitiveOptions write FCaseSensitiveOptions;
    property StopOnException: Boolean read FStopOnException write FStopOnException;
    property ExceptionExitCode: LongInt read FExceptionExitCode write FExceptionExitCode;
    { empty: every type of message }
    property EventLogFilter: TEventLogTypes read FEventLogFilter write FEventLogFilter;
  end;

var
  CustomApplication: TCustomApplication = nil;

implementation

const
  { what an option takes }
  optUnknown = -1;
  optPlain = 0;
  optNeeds = 1;
  optMay = 2;

constructor TCustomApplication.Create(AOwner: TComponent);
begin
  inherited Create(AOwner);
  FOptionChar := '-';
  FCaseSensitiveOptions := True;
end;

function TCustomApplication.GetEnvironmentVar(VarName: string): string;
begin
  Result := GetEnvironmentVariable(VarName);
end;

function TCustomApplication.GetExeName: string;
begin
  Result := System.ParamStr(0);
end;

function TCustomApplication.GetLocation: string;
begin
  Result := ExtractFilePath(GetExeName);
end;

procedure TCustomApplication.SetTitle(const AValue: string);
begin
  FTitle := AValue;
end;

function TCustomApplication.GetConsoleApplication: Boolean;
begin
  Result := True;
end;

procedure TCustomApplication.DoRun;
begin
  { for descendants }
end;

function TCustomApplication.GetParams(Index: Integer): string;
begin
  Result := System.ParamStr(Index);
end;

function TCustomApplication.GetParamCount: Integer;
begin
  Result := System.ParamCount;
end;

procedure TCustomApplication.DoLog(EventType: TEventType; const Msg: string);
begin
  { for descendants }
end;

procedure TCustomApplication.Initialize;
begin
  FTerminated := False;
end;

procedure TCustomApplication.Run;
begin
  repeat
    try
      DoRun;
    except
      HandleException(Self);
    end;
  until FTerminated;
end;

procedure TCustomApplication.HandleException(Sender: TObject);
var o: TObject; e: Exception;
begin
  o := TObject(ExceptObject);
  if o is Exception then
  begin
    e := Exception(o);
    if Assigned(FOnException) then FOnException(Sender, e)
    else ShowException(e);
  end;
  if FStopOnException then Terminate(FExceptionExitCode);
end;

procedure TCustomApplication.ShowException(E: Exception);
begin
  SysUtils.ShowException(E, ExceptAddr);
end;

procedure TCustomApplication.Terminate;
begin
  Terminate(ExitCode);
end;

procedure TCustomApplication.Terminate(AExitCode: Integer);
begin
  FTerminated := True;
  ExitCode := AExitCode;
end;

function TCustomApplication.SameOption(const A, B: string): Boolean;
begin
  if FCaseSensitiveOptions then Result := A = B
  else Result := LowerCase(A) = LowerCase(B);
end;

function TCustomApplication.FindOptionIndex(const S: string; var Longopt: Boolean; StartAt: Integer): Integer;
{ from the last argument back }
var i, p: Integer; o: string;
begin
  Result := -1;
  i := StartAt;
  if i = -1 then i := GetParamCount;
  while (Result = -1) and (i > 0) do
  begin
    o := GetParams(i);
    if (Length(o) > 1) and (o[1] = FOptionChar) then
    begin
      Delete(o, 1, 1);
      Longopt := o[1] = FOptionChar;
      if Longopt then
      begin
        Delete(o, 1, 1);
        p := Pos('=', o);
        if p > 0 then SetLength(o, p - 1);
      end;
      if SameOption(o, S) then Result := i;
    end;
    Dec(i);
  end;
end;

function TCustomApplication.GetOptionAtIndex(AIndex: Integer; IsLong: Boolean): string;
var o: string; p: Integer;
begin
  Result := '';
  if AIndex = -1 then Exit;
  if IsLong then
  begin
    o := GetParams(AIndex);
    p := Pos('=', o);
    if p > 0 then Result := Copy(o, p + 1, Length(o));
  end
  else if AIndex < GetParamCount then
  begin
    o := GetParams(AIndex + 1);
    if Copy(o, 1, 1) <> FOptionChar then Result := o;
  end;
end;

function TCustomApplication.GetOptionValue(const S: string): string;
var i: Integer; b: Boolean;
begin
  b := False;
  i := FindOptionIndex(S, b);
  Result := GetOptionAtIndex(i, b);
end;

function TCustomApplication.GetOptionValue(const C: Char; const S: string): string;
var i: Integer; b: Boolean;
begin
  b := False;
  i := FindOptionIndex(C, b);
  if i = -1 then i := FindOptionIndex(S, b);
  Result := GetOptionAtIndex(i, b);
end;

function TCustomApplication.GetOptionValues(const C: Char; const S: string): TStringArray;
var i, turn: Integer; b: Boolean; nm: string;
begin
  Result := nil;
  for turn := 0 to 1 do
  begin
    if turn = 0 then nm := C else nm := S;
    if nm = '' then continue;
    i := FindOptionIndex(nm, b, GetParamCount);
    while i <> -1 do
    begin
      SetLength(Result, Length(Result) + 1);
      Result[High(Result)] := GetOptionAtIndex(i, b);
      i := FindOptionIndex(nm, b, i - 1);
      if i = 0 then i := -1;
    end;
  end;
end;

function TCustomApplication.HasOption(const S: string): Boolean;
var b: Boolean;
begin
  Result := FindOptionIndex(S, b) <> -1;
end;

function TCustomApplication.HasOption(const C: Char; const S: string): Boolean;
var b: Boolean;
begin
  Result := (FindOptionIndex(C, b) <> -1) or (FindOptionIndex(S, b) <> -1);
end;

function TCustomApplication.OptionKind(const nm: string; const Known: array of string): Integer;
var i, colons: Integer; k: string;
begin
  Result := optUnknown;
  if nm = '' then Exit;
  for i := 0 to High(Known) do
  begin
    k := Known[i];
    colons := 0;
    while (colons < 2) and (k <> '') and (k[Length(k)] = ':') do
    begin
      Inc(colons);
      SetLength(k, Length(k) - 1);
    end;
    if SameOption(k, nm) then
    begin
      if colons = 0 then Result := optPlain
      else if colons = 1 then Result := optNeeds
      else Result := optMay;
      Exit;
    end;
  end;
end;

function TCustomApplication.Check(const ShortOptions: string; const Longopts: array of string; Opts, NonOpts: TStrings; AllErrors: Boolean): string;
var shorts: array of string; i, j, n, kind, p: Integer; o, val, nxt: string; stop: Boolean;

  procedure Bad(const fmt, what: string);
  begin
    if Result <> '' then Result := Result + LineEnding;
    Result := Result + Format(fmt, [i, what]);
    if not AllErrors then stop := True;
  end;

begin
  Result := '';
  stop := False;
  { `hf:o::` as h, f:, o:: }
  n := 0;
  for i := 1 to Length(ShortOptions) do
    if (ShortOptions[i] = ':') and (n > 0) then shorts[n - 1] := shorts[n - 1] + ':'
    else
    begin
      Inc(n);
      SetLength(shorts, n);
      shorts[n - 1] := ShortOptions[i];
    end;
  i := 1;
  while (i <= GetParamCount) and not stop do
  begin
    o := GetParams(i);
    if (o = '') or (o[1] <> FOptionChar) then
    begin
      if NonOpts <> nil then NonOpts.Add(o);
    end
    else if o = FOptionChar then Bad('Invalid option at position %d: "%s"', o)
    else if o[2] = FOptionChar then
    begin
      Delete(o, 1, 2);
      p := Pos('=', o);
      val := '';
      if p > 0 then
      begin
        val := Copy(o, p + 1, Length(o));
        SetLength(o, p - 1);
      end;
      kind := OptionKind(o, Longopts);
      if kind = optUnknown then Bad('Invalid option at position %d: "%s"', o)
      else if (p > 0) and (kind = optPlain) then Bad('Option at position %d does not allow an argument: %s', o)
      else if (p = 0) and (kind = optNeeds) then Bad('Option at position %d needs an argument : %s', o);
      if (p > 0) and (Opts <> nil) and not stop then Opts.Add(o + '=' + val);
    end
    else
    begin
      j := 2;
      while (j <= Length(o)) and not stop do
      begin
        kind := OptionKind(o[j], shorts);
        if kind = optUnknown then Bad('Invalid option at position %d: "%s"', o[j])
        else if kind <> optPlain then
        begin
          nxt := '';
          if (j = Length(o)) and (i < GetParamCount) then nxt := GetParams(i + 1);
          if (nxt <> '') and (nxt[1] <> FOptionChar) then
          begin
            if Opts <> nil then Opts.Add(o[j] + '=' + nxt);
            Inc(i);
          end
          else if kind = optNeeds then
          begin
            Bad('Option at position %d needs an argument : %s', o[j]);
            Break;
          end;
        end;
        Inc(j);
      end;
    end;
    Inc(i);
  end;
end;

function TCustomApplication.CheckOptions(const ShortOptions: string; const Longopts: TStrings; Opts, NonOpts: TStrings; AllErrors: Boolean): string;
var l: array of string; i: Integer;
begin
  l := nil;
  if Longopts <> nil then
  begin
    SetLength(l, Longopts.Count);
    for i := 0 to Longopts.Count - 1 do l[i] := Longopts[i];
  end;
  Result := Check(ShortOptions, l, Opts, NonOpts, AllErrors);
end;

function TCustomApplication.CheckOptions(const ShortOptions: string; const Longopts: array of string; Opts, NonOpts: TStrings; AllErrors: Boolean): string;
begin
  Result := Check(ShortOptions, Longopts, Opts, NonOpts, AllErrors);
end;

function TCustomApplication.CheckOptions(const ShortOptions: string; const Longopts: TStrings; AllErrors: Boolean): string;
begin
  Result := CheckOptions(ShortOptions, Longopts, nil, nil, AllErrors);
end;

function TCustomApplication.CheckOptions(const ShortOptions: string; const LongOpts: array of string; AllErrors: Boolean): string;
begin
  Result := Check(ShortOptions, LongOpts, nil, nil, AllErrors);
end;

function TCustomApplication.CheckOptions(const ShortOptions: string; const LongOpts: string; AllErrors: Boolean): string;
{ the names separated by white space }
var l: TStringList; i, from: Integer;
begin
  l := TStringList.Create;
  try
    from := 1;
    for i := 1 to Length(LongOpts) + 1 do
    begin
      if i <= Length(LongOpts) then
        if not (LongOpts[i] in [' ', #9, #10, #13]) then continue;
      if i > from then l.Add(Copy(LongOpts, from, i - from));
      from := i + 1;
    end;
    Result := CheckOptions(ShortOptions, l, nil, nil, AllErrors);
  finally
    l.Free;
  end;
end;

procedure TCustomApplication.GetNonOptions(const ShortOptions: string; const Longopts: array of string; NonOptions: TStrings);
var s: string;
begin
  s := Check(ShortOptions, Longopts, nil, NonOptions, True);
  if s <> '' then raise EListError.Create(s);
end;

function TCustomApplication.GetNonOptions(const ShortOptions: string; const Longopts: array of string): TStringArray;
var l: TStringList; i: Integer;
begin
  Result := nil;
  l := TStringList.Create;
  try
    GetNonOptions(ShortOptions, Longopts, l);
    SetLength(Result, l.Count);
    for i := 0 to l.Count - 1 do Result[i] := l[i];
  finally
    l.Free;
  end;
end;

procedure TCustomApplication.GetEnvironmentList(List: TStrings; NamesOnly: Boolean);
var i, p: Integer; s: string;
begin
  for i := 1 to GetEnvironmentVariableCount do
  begin
    s := GetEnvironmentString(i);
    if NamesOnly then
    begin
      p := Pos('=', s);
      if p > 0 then SetLength(s, p - 1);
    end;
    List.Add(s);
  end;
end;

procedure TCustomApplication.GetEnvironmentList(List: TStrings);
begin
  GetEnvironmentList(List, False);
end;

procedure TCustomApplication.Log(EventType: TEventType; const Msg: string);
begin
  if (FEventLogFilter = []) or (EventType in FEventLogFilter) then DoLog(EventType, Msg);
end;

procedure TCustomApplication.Log(EventType: TEventType; const Fmt: string; const Args: array of const);
begin
  Log(EventType, Format(Fmt, Args));
end;

end.
