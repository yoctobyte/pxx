program test_a_nested_routine_and_the_classs_members;
{$mode objfpc}{$H+}
uses names_scope_unit, names_scope_private_unit;
type
  TRec = record A, Fld, Z: Integer; end;
  TC = class(TAnc)
  private FP: Integer; class var CV: Integer;
  public
    Fld: Integer; R: TRec; Arr: array[0..2] of Integer; Cb: TShape;
    const K = 7; Tk: Integer = 8; S: string = 'cs';
    property Prop: Integer read FP write FP;
    function GetIdx(i: Integer): Integer; procedure SetIdx(i, v: Integer);
    property Idx[i: Integer]: Integer read GetIdx write SetIdx;
    function Meth: Integer; function MethA(a: Integer): Integer; class function CM: Integer;
    procedure Go(Par: Integer);
    procedure Shadow;
  end;
var A, Fld, FP, CV, Prop, Z: Integer; Arr: array[0..2] of Integer; Cb: Integer; Idx: array[0..2] of Integer; Par: Integer = 600; Loc: Integer = 601;
const K = 70; Tk = 80; S = 'gs';
function Meth: Integer; begin Meth := 1000; end;
function MethA(a: Integer): Integer; begin MethA := 2000 + a; end;
function CM: Integer; begin CM := 3000; end;
function TC.GetIdx(i: Integer): Integer; begin Result := Arr[i] * 2; end;
procedure TC.SetIdx(i, v: Integer); begin Arr[i] := v; end;
function TC.Meth: Integer; begin Result := Fld + 1; end;
function TC.MethA(a: Integer): Integer; begin Result := Fld + a; end;
class function TC.CM: Integer; begin Result := 33; end;
procedure TC.Go(Par: Integer);
var Loc: Integer;
  procedure N;
  begin
    Fld := 11; FP := 12; CV := 13; Arr[1] := 14; Prop := Prop + 1; Idx[2] := 15; Pub := 16; Prot := 17; Hid := 18;
    writeln(Fld, ' ', FP, ' ', CV, ' ', Arr[1], ' ', Prop, ' ', Idx[2], ' ', K, ' ', Tk, ' ', S);
    writeln(Meth, ' ', MethA(5), ' ', CM, ' ', Par, ' ', Loc, ' ', Pub, ' ', Prot, ' ', Hid);
    R.A := 1; R.Fld := 2;
    with R do begin A := 5; Fld := Fld + 20; Z := K; end;
    writeln(R.A, ' ', R.Fld, ' ', R.Z, ' ', Fld);
    Inc(Fld); Inc(Arr[1], 2); writeln(Fld, ' ', Arr[1], ' ', names_scope_private_unit.Pub, ' ', High(Arr));
    Fld := Fld + 3; with R, Cb do begin Count := Fld; if A > 1 then Fld := 50 else Fld := 51; end; writeln(Fld, ' ', R.Fld, ' ', Cb.Count); if Fld = 15 then with R do Z := Fld else Fld := 0;
    case Fld of 15: writeln('fifteen'); else writeln(Fld); end;
  end;
  procedure M(Fld: Integer);
  var K: Integer;
    procedure Deep; var Arr: string; begin Arr := 'dd'; writeln(Fld, K, Arr, Self.Fld, ' ', Tk, ' ', Prop); Prop := 77; end;
  begin K := 3; Deep; end;
begin Loc := 4; Cb := TShape.Create; N; M(9); writeln(Prop, ' ', FP); end;
procedure TC.Shadow;
const K9 = 'inner';
  procedure N; begin writeln(K9, ' ', Tk); end;
begin N; end;
var c: TC;
begin
  c := TC.Create; c.Go(6); c.Shadow;
  writeln(A, ' ', Fld, ' ', FP, ' ', CV, ' ', Prop, ' ', Z, ' ', Arr[1], ' ', Cb, ' ', Idx[2], ' ', Par, ' ', Loc, ' ', Pub, ' ', Prot, ' ', Hid);
  writeln(c.Fld, ' ', TC.CV, ' ', c.Pub);
end.
