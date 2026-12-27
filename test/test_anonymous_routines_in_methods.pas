{ Self, class members, nested, constants; fpc 3.2.2 has none of it }
{$mode delphi}
uses SysUtils, Classes;
type
  TAct = reference to procedure; TIntAct = reference to procedure(i: Integer); TCmp<T> = reference to function(const a, b: T): Integer; TGet = reference to function: string;
  TBox = class private FItems: array of Integer; FName: string; FOn: TIntAct; class var Made: Integer; procedure Hit(i: Integer); function GetTop: Integer;
    public const Big = 100; public constructor Create(const n: string); destructor Destroy; override; procedure Each(a: TIntAct); function Sum: Integer; function Lazy(k: Integer): TGet; procedure Wire; property Top: Integer read GetTop; property OnHit: TIntAct read FOn write FOn; end;
  TSorter = class class procedure Sort<T>(var a: array of T; c: TCmp<T>); static; end;
constructor TBox.Create(const n: string); begin FName := n; Inc(Made); FItems := [3, 1, 2]; end;
destructor TBox.Destroy; begin WriteLn('~', FName); inherited; end;
procedure TBox.Hit(i: Integer); begin WriteLn(FName, ' hit ', i); end;
function TBox.GetTop: Integer; begin Result := FItems[High(FItems)]; end;
procedure TBox.Each(a: TIntAct); var x: Integer; begin for x in FItems do a(x); end;
function TBox.Sum: Integer; var t: Integer; begin t := 0; Each(procedure(i: Integer) begin t := t + i; if i = 2 then Hit(i); end); Result := t; end;
function TBox.Lazy(k: Integer): TGet;
const Pre = 'P' + '-'; Two: Integer = 2;
begin Result := function: string var j: Integer; begin Result := Pre; for j := 1 to k do Result := Result + FName + IntToStr(Top + Two + Big + Made); if Self.FName = '' then Exit('none'); end; end;
procedure TBox.Wire; begin FOn := procedure(i: Integer) var a: TAct; begin a := procedure begin Hit(i * 10); FName := FName + '+'; Inc(i); end; a(); a; WriteLn(i, ' ', Self.FName); end; end;
class procedure TSorter.Sort<T>(var a: array of T; c: TCmp<T>); var i, j: Integer; t: T; begin for i := 0 to High(a) do for j := i + 1 to High(a) do if c(a[j], a[i]) < 0 then begin t := a[i]; a[i] := a[j]; a[j] := t; end; end;
procedure Outer; var n: Integer;
  procedure Inner(m: Integer); var a: TAct; begin a := procedure begin Inc(m, 5); end; a; a; WriteLn('inner ', m); end;
begin n := 1; Inner(n); Inner(n + 1); end;
var b: TBox; g: TGet; w: array[0..3] of string = ('pear', 'fig', 'banana', 'kiwi'); s: string; total: Integer; act: TAct; desc: Boolean; x: TIntAct;
begin
  b := TBox.Create('bx'); WriteLn(b.Sum); g := b.Lazy(2); WriteLn(g()); b.Wire; b.OnHit(4); if Assigned(b.OnHit) then b.OnHit(1);
  desc := False; TSorter.Sort<string>(w, function(const a, b: string): Integer begin Result := Length(a) - Length(b); if desc then Result := -Result; end); for s in w do Write(s, ' '); WriteLn;
  desc := True; TSorter.Sort<string>(w, function(const a, b: string): Integer begin Result := CompareStr(b, a) end); for s in w do Write(s, ' '); WriteLn;
  total := 0; b.Each(procedure(i: Integer) begin total := total + i end); WriteLn(total); act := nil; if not Assigned(act) then WriteLn('nil');
  act := procedure begin raise Exception.Create('boom'); end; try act; except on e: Exception do WriteLn(e.Message); end;
  x := b.OnHit; x(0); x := nil; Outer; b.OnHit := nil; b.Free;
end.
