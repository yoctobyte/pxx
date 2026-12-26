{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Generics.Collections;
type
  TAccount = class;
  TTxKind = (txIn, txOut, txFee);
  TTx = record Kind: TTxKind; Amount: Currency; When: TDateTime; Note: string; class function New(k: TTxKind; a: Currency; const n: string): TTx; static; function Signed: Currency; end;
  TAccountEvent = procedure(Sender: TAccount; const Tx: TTx; var Allow: Boolean) of object;
  EFunds = class(Exception) public Missing: Currency; constructor Create(m: Currency); reintroduce; end;
  TAccount = class
  strict private FBal: Currency; FTx: TList<TTx>;
  private FOnTx: TAccountEvent; function GetTx(i: Integer): TTx; function GetCount: Integer;
  public const MinBalance: Currency = -10; constructor Create; destructor Destroy; override;
    procedure Post(const t: TTx); function Total(k: TTxKind): Currency; property Balance: Currency read FBal; property Tx[i: Integer]: TTx read GetTx; default; property Count: Integer read GetCount; property OnTx: TAccountEvent read FOnTx write FOnTx; end;
  TGuard = class Log: TStringList; constructor Create; destructor Destroy; override; procedure Check(Sender: TAccount; const Tx: TTx; var Allow: Boolean); end;
class function TTx.New(k: TTxKind; a: Currency; const n: string): TTx; begin Result.Kind := k; Result.Amount := a; Result.When := EncodeDate(2026, 1, 2 + Ord(k)); Result.Note := n; end;
function TTx.Signed: Currency; begin if Kind = txIn then Result := Amount else Result := -Amount; end;
constructor EFunds.Create(m: Currency); begin inherited CreateFmt('short by %m', [m]); Missing := m; end;
constructor TAccount.Create; begin inherited; FTx := TList<TTx>.Create; end; destructor TAccount.Destroy; begin FTx.Free; inherited; end;
function TAccount.GetTx(i: Integer): TTx; begin Result := FTx[i]; end; function TAccount.GetCount: Integer; begin Result := FTx.Count; end;
procedure TAccount.Post(const t: TTx); var ok: Boolean; begin ok := True; if Assigned(FOnTx) then FOnTx(Self, t, ok); if not ok then Exit; if FBal + t.Signed < MinBalance then raise EFunds.Create(MinBalance - (FBal + t.Signed)); FBal := FBal + t.Signed; FTx.Add(t); end;
function TAccount.Total(k: TTxKind): Currency; var t: TTx; begin Result := 0; for t in FTx do if t.Kind = k then Result := Result + t.Amount; end;
constructor TGuard.Create; begin Log := TStringList.Create; end; destructor TGuard.Destroy; begin Log.Free; inherited; end;
procedure TGuard.Check(Sender: TAccount; const Tx: TTx; var Allow: Boolean); begin Log.Add(Format('%s:%.2f@%s', [Tx.Note, Tx.Amount, FormatDateTime('d/m', Tx.When)])); Allow := Tx.Amount < 1000; end;
var a: TAccount; g: TGuard; i: Integer;
begin
  CurrencyString := 'E'; CurrencyFormat := 0; DecimalSeparator := '.';
  a := TAccount.Create; g := TGuard.Create; a.OnTx := g.Check;
  a.Post(TTx.New(txIn, 100.25, 'pay')); a.Post(TTx.New(txOut, 30.1, 'food')); a.Post(TTx.New(txFee, 0.05, 'fee')); a.Post(TTx.New(txIn, 5000, 'scam'));
  try a.Post(TTx.New(txOut, 90, 'rent')); except on e: EFunds do WriteLn(e.Message, ' ', e.Missing:0:4); end;
  WriteLn(a.Balance:0:2, ' ', a.Count, ' ', a.Total(txOut):0:2, ' ', CurrToStr(a.Balance), ' ', a[1].Note); for i := 0 to g.Log.Count - 1 do WriteLn(g.Log[i]); g.Free; a.Free;
end.
