{$mode objfpc}{$H+}{$modeswitch advancedrecords}{$interfaces corba}
uses SysUtils, Classes, Math, StrUtils, DateUtils;
type
  IShape = interface ['{11111111-2222-3333-4444-555555555555}'] function Area: Double; function Name: string; end;
  TSh = class(TObject, IShape) function Area: Double; virtual; abstract; function Name: string; virtual; end;
  TSq = class(TSh) s: Double; constructor Create(a: Double); function Area: Double; override; function Name: string; override; end;
  TCi = class(TSh) r: Double; constructor Create(a: Double); function Area: Double; override; end;
  TDay = (mon, tue, wed, thu, fri); TDays = set of TDay;
  TVar = record case kind: Byte of 0: (i: LongInt); 1: (d: Double); 2: (c: array[0..7] of Char); end;
  TNode = class next: TNode; v: LongInt; end;
  EMine = class(Exception) code: LongInt; constructor Create(c: LongInt); end;
  TEv = procedure(Sender: TObject; n: LongInt) of object;
  TBtn = class FOn: TEv; cnt: LongInt; procedure Click; procedure H(Sender: TObject; n: LongInt); property OnClick: TEv read FOn write FOn; end;
  TMat = array[1..3, 1..3] of LongInt;
function TSh.Name: string; begin Result := 'shape:' + ClassName; end;
constructor TSq.Create(a: Double); begin s := a; end; function TSq.Area: Double; begin Result := s * s; end; function TSq.Name: string; begin Result := 'sq/' + inherited Name; end;
constructor TCi.Create(a: Double); begin r := a; end; function TCi.Area: Double; begin Result := Pi * r * r; end;
constructor EMine.Create(c: LongInt); begin inherited CreateFmt('mine %d', [c]); code := c; end;
procedure TBtn.Click; begin if Assigned(FOn) then FOn(Self, 42); end; procedure TBtn.H(Sender: TObject; n: LongInt); begin cnt := cnt + n; WriteLn(Sender = Self, cnt); end;
function Fact(n: LongInt): Int64; begin if n < 2 then Exit(1); Result := n * Fact(n - 1); end;
procedure Swap2(var a, b: LongInt); var t: LongInt; begin t := a; a := b; b := t; end;
function Tr(const m: TMat): TMat; var i, j: LongInt; begin for i := 1 to 3 do for j := 1 to 3 do Result[j, i] := m[i, j]; end;
var sh: array of TSh; x: TSh; i, j: LongInt; ds: TDays; d: TDay; v: TVar; h, n: TNode; b: TBtn; m: TMat; s: string; is1: IShape; f: Text; q: QWord; dt: TDateTime;
begin
  SetLength(sh, 2); sh[0] := TSq.Create(3); sh[1] := TCi.Create(1); for x in sh do WriteLn(x.Name, ' ', x.Area:0:4); is1 := sh[0]; WriteLn(is1.Area:0:1, is1.Name);
  ds := [mon, wed..fri]; Exclude(ds, thu); Include(ds, tue); for d in ds do Write(Ord(d), d, ' '); WriteLn(ds * [wed, thu] = [wed], ds >= [mon], Low(TDay), High(TDay), Succ(mon), Pred(fri));
  v.kind := 1; v.d := 1.5; WriteLn(v.i, ' ', Ord(v.c[7]), ' ', SizeOf(v));
  h := nil; for i := 1 to 4 do begin n := TNode.Create; n.v := i; n.next := h; h := n; end; n := h; while n <> nil do begin Write(n.v); n := n.next; end; WriteLn;
  try try raise EMine.Create(7); finally WriteLn('fin'); end; except on e: EMine do WriteLn(e.Message, e.code); on e: Exception do WriteLn('no'); end;
  try i := 0; WriteLn(5 div i); except on e: EDivByZero do WriteLn(e.ClassName, ' ', e.Message); end;
  try s := ''; i := StrToInt('12x'); except on e: EConvertError do WriteLn(e.Message); end;
  b := TBtn.Create; b.Click; b.OnClick := @b.H; b.Click; b.Click;
  WriteLn(Fact(20)); i := 1; j := 2; Swap2(i, j); WriteLn(i, j); for i := 1 to 3 do for j := 1 to 3 do m[i, j] := i * 10 + j; m := Tr(m); WriteLn(m[1, 3], m[3, 1], m[2, 2]);
  WriteLn(Format('%5d|%-5d|%.3d|%x|%8.3f|%s|%%|%e|%g|%n', [42, 42, 7, 255, 3.14159, 'z', 1234.5, 0.0001, 1234567.891]));
  WriteLn(UpperCase('abc'), Trim('  x '), Copy('hello', 2, 3), Pos('l', 'hello'), StringReplace('aXbX', 'X', '-', [rfReplaceAll]), ReverseString('abc'), DupeString('ab', 3), LeftStr('hello', 2), RightStr('hello', 2), IfThen(True, 'y', 'n'));
  WriteLn(Max(3, 5), Min(2.5, 1.5):0:1, Power(2, 10):0:0, Ceil(1.2), Floor(-1.2), Round(2.5), Round(3.5), Trunc(-2.7), Frac(2.25):0:2, Sign(-5), 17 mod 5, -17 mod 5, -17 div 5, Hypot(3, 4):0:0);
  dt := EncodeDate(2024, 2, 29) + EncodeTime(13, 45, 30, 0); WriteLn(FormatDateTime('yyyy-mm-dd hh:nn:ss', dt), DayOfWeek(dt), IsLeapYear(2024), FormatDateTime('ddd d mmm yy', IncMonth(dt, 12)), DaysBetween(dt, dt + 10.5), YearOf(dt));
  q := High(QWord); WriteLn(q, ' ', q div 10, ' ', q shr 60, ' ', Int64(q), ' ', High(Int64), Low(Int64)); WriteLn(HexStr(255, 4), BinStr(5, 4), IntToHex(48879, 6), StrToIntDef('zz', -1), FloatToStr(0.1), ' ', FloatToStrF(1234.567, ffFixed, 8, 2), CurrToStr(12.5), BoolToStr(True, True));
  s := 'abc'; case s of 'abc': WriteLn('one'); 'd'..'f': WriteLn('two') else WriteLn('three'); end; case Length(s) of 0..2: WriteLn('s'); 3, 4: WriteLn('m'); end;
end.
