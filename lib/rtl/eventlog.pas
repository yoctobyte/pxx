{ SPDX-License-Identifier: Zlib }
unit eventlog;
{ Messages with a time and a kind, to a file, the console or the system's log;
  of fpc by its interface. The system's log is the socket /dev/log; without one
  the messages go nowhere, unless RaiseExceptionOnError says so.
  feature-p-eventlog-unit }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes;

type
  TLogType = (ltSystem, ltFile, ltStdOut, ltStdErr);
  TLogCodeEvent = procedure(Sender: TObject; var Code: DWord) of object;
  TLogCategoryEvent = procedure(Sender: TObject; var Code: Word) of object;
  TLogMessageEvent = procedure(Sender: TObject; EventType: TEventType; const Msg: string) of object;

  ELogError = class(Exception);

  TEventLog = class(TComponent)
  private
    FAppendContent, FActive, FRaise, FPaused: Boolean;
    FStream: TFileStream;
    FSock: Integer;
    FIdentification, FFileName, FTimeStampFormat: string;
    FDefaultEventType: TEventType;
    FLogType: TLogType;
    FCustomLogType: Word;
    FEventIDOffset: DWord;
    FOnGetCustomCategory: TLogCategoryEvent;
    FOnGetCustomEventID, FOnGetCustomEvent: TLogCodeEvent;
    FOnLogMessage: TLogMessageEvent;
    procedure SetActive(const Value: Boolean);
    procedure SetIdentification(const Value: string);
    procedure SetLogType(const Value: TLogType);
    procedure SetFileName(const Value: string);
    procedure Open;
    procedure Close;
    function LineOf(EventType: TEventType; const Msg: string): string;
    procedure ToSystem(EventType: TEventType; const Msg: string);
  protected
    procedure CheckInactive;
    procedure EnsureActive;
    function MapTypeToEvent(EventType: TEventType): DWord;
    function MapTypeToCategory(EventType: TEventType): Word;
    function MapTypeToEventID(EventType: TEventType): DWord;
  public
    destructor Destroy; override;
    function EventTypeToString(E: TEventType): string;
    function RegisterMessageFile(AFileName: string): Boolean; virtual;
    function UnRegisterMessageFile: Boolean; virtual;
    procedure Pause;
    procedure Resume;
    procedure Log(EventType: TEventType; const Msg: string); overload;
    procedure Log(EventType: TEventType; const Fmt: string; Args: array of const); overload;
    procedure Log(const Msg: string); overload;
    procedure Log(const Fmt: string; Args: array of const); overload;
    procedure Warning(const Msg: string); overload;
    procedure Warning(const Fmt: string; Args: array of const); overload;
    procedure Error(const Msg: string); overload;
    procedure Error(const Fmt: string; Args: array of const); overload;
    procedure Debug(const Msg: string); overload;
    procedure Debug(const Fmt: string; Args: array of const); overload;
    procedure Info(const Msg: string); overload;
    procedure Info(const Fmt: string; Args: array of const); overload;
  published
    property AppendContent: Boolean read FAppendContent write FAppendContent;
    property Identification: string read FIdentification write SetIdentification;
    property LogType: TLogType read FLogType write SetLogType;
    property Active: Boolean read FActive write SetActive;
    property RaiseExceptionOnError: Boolean read FRaise write FRaise;
    property DefaultEventType: TEventType read FDefaultEventType write FDefaultEventType;
    property FileName: string read FFileName write SetFileName;
    property TimeStampFormat: string read FTimeStampFormat write FTimeStampFormat;
    property CustomLogType: Word read FCustomLogType write FCustomLogType;
    property EventIDOffset: DWord read FEventIDOffset write FEventIDOffset;
    property OnGetCustomCategory: TLogCategoryEvent read FOnGetCustomCategory write FOnGetCustomCategory;
    property OnGetCustomEventID: TLogCodeEvent read FOnGetCustomEventID write FOnGetCustomEventID;
    property OnGetCustomEvent: TLogCodeEvent read FOnGetCustomEvent write FOnGetCustomEvent;
    property OnLogMessage: TLogMessageEvent read FOnLogMessage write FOnLogMessage;
    property Paused: Boolean read FPaused write FPaused;
  end;

resourcestring
  SLogInfo = 'Info';
  SLogWarning = 'Warning';
  SLogError = 'Error';
  SLogDebug = 'Debug';
  SLogCustom = 'Custom (%d)';
  SErrLogFailedMsg = 'Failed to log entry (Error: %s)';
  SErrLogOpenStdOut = 'Standard Output not available for logging';
  SErrLogOpenStdErr = 'Standard Error not available for logging';

implementation

{$ifdef PXX_PLATFORM_POSIX}
uses platform;
{$endif}

destructor TEventLog.Destroy;
begin
  Active := False;
  inherited Destroy;
end;

procedure TEventLog.CheckInactive;
begin
  if FActive then
    raise ELogError.Create('Operation not allowed when eventlog is active.');
end;

procedure TEventLog.EnsureActive;
begin
  if not FActive then Active := True;
end;

procedure TEventLog.SetActive(const Value: Boolean);
begin
  if Value = FActive then Exit;
  if Value then Open else Close;
  FActive := Value;
end;

procedure TEventLog.SetIdentification(const Value: string);
begin
  FIdentification := Value;
end;

procedure TEventLog.SetLogType(const Value: TLogType);
begin
  CheckInactive;
  FLogType := Value;
end;

procedure TEventLog.SetFileName(const Value: string);
begin
  CheckInactive;
  FFileName := Value;
end;

procedure TEventLog.Open;
begin
  case FLogType of
    ltFile:
      begin
        if FFileName = '' then
          FFileName := ChangeFileExt(ParamStr(0), '.log');
        if FAppendContent and FileExists(FFileName) then
        begin
          FStream := TFileStream.Create(FFileName, fmOpenReadWrite or fmShareDenyWrite);
          FStream.Seek(0, soEnd);
        end
        else
        begin
          FStream := TFileStream.Create(FFileName, fmCreate);
        end;
      end;
    ltSystem:
      begin
        FSock := -1;
{$ifdef PXX_PLATFORM_POSIX}
        FSock := PalSocket(1, 2, 0);       { AF_UNIX, SOCK_DGRAM }
        if (FSock >= 0) and (PalConnectUnix(FSock, '/dev/log') < 0) then
        begin
          PalSocketClose(FSock);
          FSock := -1;
        end;
{$endif}
        if (FSock < 0) and FRaise then
          raise ELogError.CreateFmt(SErrLogFailedMsg, ['/dev/log']);
      end;
  end;
end;

procedure TEventLog.Close;
begin
  FreeAndNil(FStream);
{$ifdef PXX_PLATFORM_POSIX}
  if (FLogType = ltSystem) and (FSock >= 0) then PalSocketClose(FSock);
{$endif}
  FSock := -1;
end;

function TEventLog.LineOf(EventType: TEventType; const Msg: string): string;
begin
  if FTimeStampFormat = '' then FTimeStampFormat := 'yyyy-mm-dd hh:nn:ss.zzz';
  Result := Format('%s [%s %s] %s', [FIdentification,
    FormatDateTime(FTimeStampFormat, Now), EventTypeToString(EventType), Msg]);
end;

procedure TEventLog.ToSystem(EventType: TEventType; const Msg: string);
{$ifdef PXX_PLATFORM_POSIX}
var s: string;
{$endif}
begin
{$ifdef PXX_PLATFORM_POSIX}
  if FSock < 0 then Exit;
  if FIdentification = '' then
    FIdentification := ChangeFileExt(ExtractFileName(ParamStr(0)), '');
  { LOG_USER is 1 }
  s := Format('<%d>%s[%d]: %s', [8 + MapTypeToEvent(EventType), FIdentification, PalGetpid, Msg]);
  if (PalWrite(FSock, PChar(s), Length(s)) < 0) and FRaise then
    raise ELogError.CreateFmt(SErrLogFailedMsg, [Msg]);
{$endif}
end;

procedure TEventLog.Log(EventType: TEventType; const Msg: string);
var s: string;
begin
  if FPaused then Exit;
  EnsureActive;
  case FLogType of
    ltFile:
      try
        s := LineOf(EventType, Msg) + LineEnding;
        FStream.WriteBuffer(s[1], Length(s));
      except
        on E: Exception do
          if FRaise then raise ELogError.CreateFmt(SErrLogFailedMsg, [E.Message]);
      end;
    ltStdOut: WriteLn(Output, LineOf(EventType, Msg));
    ltStdErr: WriteLn(StdErr, LineOf(EventType, Msg));
    ltSystem: ToSystem(EventType, Msg);
  end;
  if Assigned(FOnLogMessage) then FOnLogMessage(Self, EventType, Msg);
end;

procedure TEventLog.Log(EventType: TEventType; const Fmt: string; Args: array of const);
begin
  Log(EventType, Format(Fmt, Args));
end;

procedure TEventLog.Log(const Msg: string);
begin
  Log(FDefaultEventType, Msg);
end;

procedure TEventLog.Log(const Fmt: string; Args: array of const);
begin
  Log(FDefaultEventType, Format(Fmt, Args));
end;

procedure TEventLog.Warning(const Msg: string);
begin
  Log(etWarning, Msg);
end;

procedure TEventLog.Warning(const Fmt: string; Args: array of const);
begin
  Log(etWarning, Format(Fmt, Args));
end;

procedure TEventLog.Error(const Msg: string);
begin
  Log(etError, Msg);
end;

procedure TEventLog.Error(const Fmt: string; Args: array of const);
begin
  Log(etError, Format(Fmt, Args));
end;

procedure TEventLog.Debug(const Msg: string);
begin
  Log(etDebug, Msg);
end;

procedure TEventLog.Debug(const Fmt: string; Args: array of const);
begin
  Log(etDebug, Format(Fmt, Args));
end;

procedure TEventLog.Info(const Msg: string);
begin
  Log(etInfo, Msg);
end;

procedure TEventLog.Info(const Fmt: string; Args: array of const);
begin
  Log(etInfo, Format(Fmt, Args));
end;

procedure TEventLog.Pause;
begin
  FPaused := True;
end;

procedure TEventLog.Resume;
begin
  FPaused := False;
end;

function TEventLog.EventTypeToString(E: TEventType): string;
begin
  case E of
    etInfo: Result := SLogInfo;
    etWarning: Result := SLogWarning;
    etError: Result := SLogError;
    etDebug: Result := SLogDebug;
  else
    Result := Format(SLogCustom, [FCustomLogType]);
  end;
end;

function TEventLog.RegisterMessageFile(AFileName: string): Boolean;
begin
  Result := True;      { a matter of Windows }
end;

function TEventLog.UnRegisterMessageFile: Boolean;
begin
  Result := True;
end;

function TEventLog.MapTypeToEvent(EventType: TEventType): DWord;
{ syslog's levels }
begin
  case EventType of
    etInfo: Result := 6;
    etWarning: Result := 4;
    etError: Result := 3;
    etDebug: Result := 7;
  else
    Result := 5;
    if FCustomLogType <> 0 then Result := FCustomLogType and 7;
    if Assigned(FOnGetCustomEvent) then FOnGetCustomEvent(Self, Result);
  end;
end;

function TEventLog.MapTypeToCategory(EventType: TEventType): Word;
begin
  Result := 0;
  if EventType <> etCustom then Result := Ord(EventType)
  else if Assigned(FOnGetCustomCategory) then FOnGetCustomCategory(Self, Result);
end;

function TEventLog.MapTypeToEventID(EventType: TEventType): DWord;
begin
  Result := FEventIDOffset;
  if EventType <> etCustom then Inc(Result, Ord(EventType))
  else if Assigned(FOnGetCustomEventID) then FOnGetCustomEventID(Self, Result);
end;

end.
