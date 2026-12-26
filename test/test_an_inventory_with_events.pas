{ Mode delphi: events, array properties, Assign, var arrays in virtual methods. }
program Inventory;
{$mode delphi}{$H+}
uses SysUtils, Classes;
type
  TItem = class;
  TItemEvent = procedure(Sender: TObject; Item: TItem; var Accept: Boolean) of object;
  TItem = class(TPersistent)
  private FName: string; FQty: Integer; FTags: array[0..3] of string; function GetTag(I: Integer): string; procedure SetTag(I: Integer; const V: string);
  public constructor Create(const AName: string; AQty: Integer); procedure Assign(Src: TPersistent); override; property Name: string read FName write FName; property Qty: Integer read FQty write FQty; property Tags[I: Integer]: string read GetTag write SetTag; default;
  end;
  TStore = class
  private FItems: TList; FOnAdd: TItemEvent; function GetItem(I: Integer): TItem; function GetCount: Integer;
  protected function DoAdd(It: TItem): Boolean; virtual;
  public constructor Create; destructor Destroy; override; function Add(const N: string; Q: Integer): TItem; procedure SplitRow(const S: string; var Parts: array of string; out Cnt: Integer); virtual; procedure Totals(var Sum, Mx: Integer; var Hist: array of Integer); virtual; property Items[I: Integer]: TItem read GetItem; default; property Count: Integer read GetCount; property OnAdd: TItemEvent read FOnAdd write FOnAdd;
  end;
  TWatcher = class procedure Check(Sender: TObject; Item: TItem; var Accept: Boolean); end;
constructor TItem.Create(const AName: string; AQty: Integer); begin inherited Create; FName := AName; FQty := AQty; end;
function TItem.GetTag(I: Integer): string; begin if (I < Low(FTags)) or (I > High(FTags)) then raise ERangeError.CreateFmt('tag %d', [I]); Result := FTags[I]; end;
procedure TItem.SetTag(I: Integer; const V: string); begin FTags[I and 3] := V; end;
procedure TItem.Assign(Src: TPersistent); begin if Src is TItem then with TItem(Src) do begin Self.FName := FName; Self.FQty := FQty; Self.FTags := FTags; end else inherited Assign(Src); end;
constructor TStore.Create; begin FItems := TList.Create; end;
destructor TStore.Destroy; var I: Integer; begin for I := FItems.Count - 1 downto 0 do TObject(FItems[I]).Free; FItems.Free; inherited; end;
function TStore.GetItem(I: Integer): TItem; begin Result := FItems[I]; end;
function TStore.GetCount: Integer; begin Result := FItems.Count; end;
function TStore.DoAdd(It: TItem): Boolean; begin Result := True; if Assigned(FOnAdd) then FOnAdd(Self, It, Result); end;
function TStore.Add(const N: string; Q: Integer): TItem; begin Result := TItem.Create(N, Q); if DoAdd(Result) then FItems.Add(Result) else FreeAndNil(Result); end;
procedure TStore.SplitRow(const S: string; var Parts: array of string; out Cnt: Integer); var P: Integer; R: string; begin R := S; Cnt := 0; repeat P := Pos(';', R); if P = 0 then P := Length(R) + 1; if Cnt <= High(Parts) then Parts[Cnt] := Trim(Copy(R, 1, P - 1)); Inc(Cnt); Delete(R, 1, P); until R = ''; end;
procedure TStore.Totals(var Sum, Mx: Integer; var Hist: array of Integer); var I: Integer; begin Sum := 0; Mx := -MaxInt; for I := 0 to Count - 1 do begin Inc(Sum, Items[I].Qty); if Self[I].Qty > Mx then Mx := Self[I].Qty; Inc(Hist[Items[I].Qty div 10 mod Length(Hist)]); end; end;
procedure TWatcher.Check(Sender: TObject; Item: TItem; var Accept: Boolean); begin Accept := Item.Qty >= 0; if not Accept then WriteLn(Sender.ClassName, ' refuses ', Item.Name); end;
function ByQty(A, B: Pointer): Integer; begin Result := TItem(B).Qty - TItem(A).Qty; if Result = 0 then Result := CompareText(TItem(A).Name, TItem(B).Name); end;
var S: TStore; W: TWatcher; P: array[0..2] of string; N, Sum, Mx, I: Integer; H: array[0..4] of Integer; It: TItem; SL: TStringList;
begin
  S := TStore.Create; W := TWatcher.Create; S.OnAdd := W.Check;
  try
    S.SplitRow(' bolt; 12 ;steel;x', P, N); WriteLn(P[0], '|', P[1], '|', P[2], '|', N);
    S.Add(P[0], StrToInt(P[1]))[1] := P[2]; S.Add('nut', 45); S.Add('bad', -1); S.Add('Gear', 12); S.Add('axle', 33);
    FillChar(H, SizeOf(H), 0); S.Totals(Sum, Mx, H); Write(Sum, ' ', Mx, ':'); for I := Low(H) to High(H) do Write(' ', H[I]); WriteLn;
    S.FItems.Sort(ByQty); for I := 0 to S.Count - 1 do Write(S[I].Name, '=', S[I].Qty, S[I][1], ' '); WriteLn;
    It := TItem.Create('', 0); It.Assign(S[2]); WriteLn(It.Name, It.Qty, It[1], It.Tags[1] = S[2].Tags[1]);
    try WriteLn(It[7]); except on E: ERangeError do WriteLn(E.ClassName, ': ', E.Message); end;
    try It.Assign(nil); except on E: EConvertError do WriteLn(E.Message); end; It.Free;
    SL := TStringList.Create; try for I := 0 to S.Count - 1 do SL.AddObject(S[I].Name, S[I]); SL.CaseSensitive := False; SL.Sorted := True; WriteLn(SL.CommaText, ' ', SL.IndexOf('GEAR'), ' ', TItem(SL.Objects[0]).Qty); finally SL.Free; end;
  finally S.Free; W.Free; end;
end.
