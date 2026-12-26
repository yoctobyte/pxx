{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Generics.Collections;
type
  TEvent<T> = procedure(Sender: TObject; const Arg: T) of object;
  TObservable<T> = class
  private type THandler = TEvent<T>;
  private FH: TList<THandler>; FV: T; procedure SetV(const x: T);
  public constructor Create; destructor Destroy; override; procedure Subscribe(const h: THandler); function Notify: Integer;
    property Value: T read FV write SetV;
  end;
  TLog = class N: Integer; procedure OnInt(Sender: TObject; const Arg: Integer); procedure OnStr(Sender: TObject; const Arg: string); end;
constructor TObservable<T>.Create; begin inherited; FH := TList<THandler>.Create; end;
destructor TObservable<T>.Destroy; begin FreeAndNil(FH); inherited; end;
procedure TObservable<T>.SetV(const x: T); begin FV := x; Notify; end;
procedure TObservable<T>.Subscribe(const h: THandler); begin FH.Add(h); end;
function TObservable<T>.Notify: Integer; var h: THandler; begin Result := 0; for h in FH do begin h(Self, FV); Inc(Result); end; end;
procedure TLog.OnInt(Sender: TObject; const Arg: Integer); begin Inc(N); WriteLn('int ', Arg, ' ', N); end;
procedure TLog.OnStr(Sender: TObject; const Arg: string); begin Inc(N); WriteLn('str ', Arg, ' ', N); end;
var a: TObservable<Integer>; b: TObservable<string>; g: TLog;
begin
  g := TLog.Create; a := TObservable<Integer>.Create; b := TObservable<string>.Create;
  a.Subscribe(g.OnInt); a.Subscribe(g.OnInt); b.Subscribe(g.OnStr);
  a.Value := 5; b.Value := 'x'; WriteLn(a.Notify + b.Notify, ' ', a.Value, b.Value);
  a.Free; b.Free; g.Free;
end.
