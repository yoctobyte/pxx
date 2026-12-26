{ Found by a batch of everyday programs. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Generics.Collections, Generics.Defaults;
type
  TShape = class abstract
  strict private FName: string;
  protected function GetArea: Double; virtual; abstract;
  public
    constructor Create(const AName: string); virtual;
    property Name: string read FName;
    property Area: Double read GetArea;
    function ToString: string; override;
  end;
  TShapeClass = class of TShape;
  TCircle = class(TShape) strict private const Pi2 = 3.0; protected function GetArea: Double; override; public R: Double; end;
  TBox = class(TShape) protected function GetArea: Double; override; public W, H: Double; end;
  TReg = class
    class var FMap: TDictionary<string, TShapeClass>;
    class constructor Create;
    class destructor Destroy;
    class function Make(const K, N: string): TShape; static;
  end;
constructor TShape.Create(const AName: string); begin inherited Create; FName := AName; end;
function TShape.ToString: string; begin Result := Format('%s(%s) %.2f', [ClassName, FName, Area]); end;
function TCircle.GetArea: Double; begin Result := R * R * Pi2; end;
function TBox.GetArea: Double; begin Result := W * H; end;
class constructor TReg.Create; begin FMap := TDictionary<string, TShapeClass>.Create; FMap.Add('c', TCircle); FMap.Add('b', TBox); end;
class destructor TReg.Destroy; begin FMap.Free; end;
class function TReg.Make(const K, N: string): TShape;
var C: TShapeClass;
begin if not FMap.TryGetValue(K, C) then raise EArgumentException.CreateFmt('no %s', [K]); Result := C.Create(N); end;
function CmpArea(constref A, B: TShape): Integer; begin if A.Area < B.Area then Result := -1 else if A.Area > B.Area then Result := 1 else Result := 0; end;
var L: TObjectList<TShape>; S: TShape; I: Integer; T: Double;
begin
  L := TObjectList<TShape>.Create(True);
  try
    S := TReg.Make('c', 'one'); TCircle(S).R := 2; L.Add(S);
    S := TReg.Make('b', 'two'); with S as TBox do begin W := 2; H := 3; end; L.Add(S);
    S := TReg.Make('b', 'three'); TBox(S).W := 1; TBox(S).H := 0.5; L.Add(S);
    try TReg.Make('x', 'bad'); except on E: EArgumentException do WriteLn(E.ClassName, ': ', E.Message); end;
    L.Sort(TComparer<TShape>.Construct(CmpArea));
    T := 0;
    for S in L do begin WriteLn(S.ToString); T := T + S.Area; end;
    WriteLn(T:0:3, ' ', L.IndexOf(S), ' ', L.Last.Name, ' ', L.First.Name);
    L.Exchange(0, 2); L.Delete(1);
    for I := 0 to L.Count - 1 do WriteLn(I, ' ', L[I].Name);
    S := L.Extract(L[0]); WriteLn(S.Name, ' ', L.Count); S.Free;
  finally L.Free; end;
end.
