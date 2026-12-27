{ procedural values }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
type TOp = function(a, b: Integer): Integer; TOps = array[Boolean] of TOp; TNotify = procedure(Sender: TObject) of object;
  TBtn = class private FOn: TNotify; FTag: Integer; public property OnClick: TNotify read FOn write FOn; property Tag: Integer read FTag write FTag default 3; procedure Click; end;
  TForm = class Log: TStringList; constructor Create; destructor Destroy; override; procedure H(Sender: TObject); procedure H2(Sender: TObject); end;
  TOpRec = record name: string[8]; op: TOp; next: ^TOpRec; end;
function Add(a, b: Integer): Integer; begin Result := a + b; end;
function Sub(a, b: Integer): Integer; begin Result := a - b; end;
function Pick(k: Integer): TOp; begin if k = 0 then Result := @Add else if k = 1 then Result := @Sub else Result := nil; end;
function Fold(const v: array of Integer; op: TOp; init: Integer = 0): Integer; var i: Integer; begin Result := init; for i := Low(v) to High(v) do Result := op(Result, v[i]); end;
constructor TForm.Create; begin Log := TStringList.Create; end; destructor TForm.Destroy; begin Log.Free; inherited; end;
procedure TForm.H(Sender: TObject); begin Log.Add('H' + IntToStr((Sender as TBtn).Tag)); end;
procedure TForm.H2(Sender: TObject); begin Log.Add('H2'); (Sender as TBtn).OnClick := @H; end;
procedure TBtn.Click; begin if Assigned(FOn) then FOn(Self); end;
const T: array[0..1] of TOpRec = ((name: 'add'; op: @Add; next: nil), (name: 'sub'; op: @Sub; next: nil));
var ops: TOps; f: TForm; b: TBtn; i: Integer; o: TOp; m1, m2: TNotify; l: TList; p: ^TOp; r: TOpRec;
begin
  ops[False] := @Add; ops[True] := @Sub; WriteLn(ops[3 > 2](7, 2), ' ', ops[2 > 3](7, 2));
  WriteLn(Pick(0)(3, 4), ' ', Pick(1)(3, 4), ' ', Assigned(Pick(2)), ' ', Pick(2) = nil);
  WriteLn(Fold([1, 2, 3], @Add), ' ', Fold([1, 2, 3], @Sub, 10), ' ', Fold([], Pick(0), 5));
  for i := 0 to High(T) do WriteLn(T[i].name, ' ', T[i].op(5, 3));
  o := ops[False]; WriteLn(o = TOp(@Add), ' ', Pointer(o) = Pointer(@Add), ' ', @o <> nil);
  p := @o; WriteLn(p^(1, 1)); r := T[1]; r.next := @T[0]; WriteLn(r.next^.op(2, 2), r.op(2, 2));
  f := TForm.Create; b := TBtn.Create; b.Click; b.Tag := 5; b.OnClick := @f.H2; b.Click; b.Click; b.Click; WriteLn(f.Log.CommaText);
  m1 := @f.H; m2 := b.OnClick; WriteLn(TMethod(m1).Code = TMethod(m2).Code, ' ', TMethod(m1).Data = Pointer(f), ' ', m1 = m2);
  l := TList.Create; l.Add(@Add); l.Add(@Sub); WriteLn(TOp(l[1])(9, 4), ' ', TOp(l[0])(9, 4)); l.Free;
  b.OnClick := nil; b.Click; WriteLn(Assigned(b.OnClick)); b.Free; f.Free;
end.
