{ mode delphi: nested classes, overloads, procedural values }
{$mode delphi}
{ delphi: procedural values without @, overloads, default params, class consts, nested classes, records with ctor, operator, strict private, sealed, abstract, final }
uses SysUtils, Classes;
type
  TOp = function(a, b: Integer): Integer; TEv = procedure(S: TObject; const m: string) of object;
  TOuter = class
  public const Mx = 5; Nm: string = 'outer'; type TIn = class private FO: TOuter; public constructor Create(o: TOuter); function Desc: string; end; TK = (kX, kY);
  private FIn: TIn; FEv: TEv; class var Cnt: Integer; function GetItem(const k: string): string; overload; function GetItem(i: Integer): string; overload;
  public constructor Create; destructor Destroy; override; property Inn: TIn read FIn; property Items[const k: string]: string read GetItem; default; property ItemsI[i: Integer]: string read GetItem; property OnEv: TEv read FEv write FEv; procedure Fire(const s: string = 'def'); class constructor Init; end;
  TPt = record X, Y: Integer; constructor Create(ax, ay: Integer); function Add(const o: TPt): TPt; overload; function Add(n: Integer): TPt; overload; class operator Add(const a, b: TPt): TPt; class operator Equal(const a, b: TPt): Boolean; class operator Implicit(const s: string): TPt; end;
  TBase = class abstract procedure Go; virtual; abstract; procedure Two; virtual; end; TLeaf = class sealed(TBase) procedure Go; override; procedure Two; override; final; end;
  TH = class procedure H(S: TObject; const m: string); end;
class constructor TOuter.Init; begin Cnt := 10; end; constructor TOuter.TIn.Create(o: TOuter); begin FO := o; end; function TOuter.TIn.Desc: string; begin Result := 'in ' + FO.Nm + IntToStr(TOuter.Mx) + IntToStr(Ord(kY)); end;
constructor TOuter.Create; begin FIn := TIn.Create(Self); Inc(Cnt); end; destructor TOuter.Destroy; begin FIn.Free; Dec(Cnt); inherited; end; function TOuter.GetItem(const k: string): string; begin Result := '<' + k + '>'; end; function TOuter.GetItem(i: Integer): string; begin Result := '#' + IntToStr(i); end; procedure TOuter.Fire(const s: string); begin if Assigned(FEv) then FEv(Self, s); end;
constructor TPt.Create(ax, ay: Integer); begin X := ax; Y := ay; end; function TPt.Add(const o: TPt): TPt; begin Result := Self + o; end; function TPt.Add(n: Integer): TPt; begin Result := TPt.Create(X + n, Y + n); end; class operator TPt.Add(const a, b: TPt): TPt; begin Result.X := a.X + b.X; Result.Y := a.Y + b.Y; end; class operator TPt.Equal(const a, b: TPt): Boolean; begin Result := (a.X = b.X) and (a.Y = b.Y); end; class operator TPt.Implicit(const s: string): TPt; var i: Integer; begin i := Pos(',', s); Result.X := StrToInt(Copy(s, 1, i - 1)); Result.Y := StrToInt(Copy(s, i + 1, 9)); end;
procedure TBase.Two; begin Write('two '); end; procedure TLeaf.Go; begin Write('go '); end; procedure TLeaf.Two; begin inherited Two; inherited; WriteLn('leaf'); end; procedure TH.H(S: TObject; const m: string); begin WriteLn(S.ClassName, ' ', m); end;
function AddF(a, b: Integer): Integer; begin Result := a + b; end; function MulF(a, b: Integer): Integer; begin Result := a * b; end; function Ap(f: TOp; a, b: Integer): Integer; begin Result := f(a, b); end; function Pick(n: Integer): TOp; begin if n = 0 then Result := AddF else Result := MulF; end;
function Ov(x: Integer): string; overload; begin Result := 'i'; end; function Ov(x: Int64): string; overload; begin Result := 'l'; end; function Ov(x: Double): string; overload; begin Result := 'd'; end; function Ov(const x: string): string; overload; begin Result := 's'; end; function Ov(x: Char): string; overload; begin Result := 'c'; end; function Ov(x: TObject): string; overload; begin Result := 'o'; end; function Ov(x: Boolean): string; overload; begin Result := 'b'; end;
var o: TOuter; p, q: TPt; f: TOp; b: TBase; h: TH; by: Byte; l64: Int64; i: Integer; sg: Single; ch: Char; s: string;
begin
  o := TOuter.Create; WriteLn(o.Inn.Desc, o['k'], o.ItemsI[3], TOuter.Cnt); h := TH.Create; o.OnEv := h.H; o.Fire; o.Fire('x'); p := TPt.Create(1, 2); q := '3,4'; WriteLn(p.Add(q).X, p.Add(5).Y, (p + q = TPt.Create(4, 6)), (p + '1,1').Y); f := AddF; WriteLn(f(2, 3), Ap(MulF, 4, 5), Ap(f, 1, 1), Pick(1)(6, 7)); b := TLeaf.Create; b.Go; b.Two; b.Free;
  by := 1; l64 := 2; i := 3; sg := 1.5; ch := 'c'; s := 'str'; WriteLn(Ov(by), Ov(l64), Ov(i), Ov(sg), Ov(ch), Ov(s), Ov(o), Ov(i > 2), Ov('a'), Ov('ab'), Ov(1.0), Ov(High(Int64)), Ov(s[1])); o.Free; h.Free; WriteLn(TOuter.Cnt);
end.
