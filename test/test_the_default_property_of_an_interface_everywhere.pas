{ after calls, fields, pointers; read and written }
{$mode objfpc}{$H+}
type IN1 = interface function Child(i: Integer): IN1; procedure Put(i: Integer; v: IN1); function Cnt: Integer; procedure SetC(n: Integer); property K[i: Integer]: IN1 read Child write Put; default; property C: Integer read Cnt write SetC; end;
TN = class(TInterfacedObject, IN1) private FK: array[0..3] of IN1; FC: Integer; public destructor Destroy; override; function Child(i: Integer): IN1; procedure Put(i: Integer; v: IN1); function Cnt: Integer; procedure SetC(n: Integer); property K[i: Integer]: IN1 read Child write Put; default; end;
TR = record n: IN1; arr: array[0..1] of IN1; end; TC = class F: IN1; P: TN; destructor Destroy; override; end; PI = ^IN1; TF = function: IN1;
var made, dead: Integer; keep: IN1;
function Mk(c: Integer): IN1; begin Result := TN.Create; Result.C := c; Inc(made); end;
destructor TN.Destroy; begin Inc(dead); inherited; end; destructor TC.Destroy; begin P.Free; inherited; end;
function TN.Child(i: Integer): IN1; begin if FK[i] = nil then FK[i] := Mk(FC * 10 + i); Result := FK[i]; end; procedure TN.Put(i: Integer; v: IN1); begin FK[i] := v; end;
function TN.Cnt: Integer; begin Result := FC; end; procedure TN.SetC(n: Integer); begin FC := n; end;
function Rec: TR; begin Result.n := keep; Result.arr[1] := Result.n; Result.arr[0] := keep[3]; end; function It: IN1; begin Result := keep; end;
procedure Go;
var r: TR; c: TC; a: array[0..1] of TR; p: PI; f: TF;
begin
 keep := Mk(1); r := Rec; c := TC.Create; c.F := keep; c.P := TN.Create; c.P.SetC(5); a[1] := r; p := @a[1].n; f := @It;
 WriteLn(Rec.n[0].Cnt, ' ', Rec().n[1].C, ' ', Rec.n.K[0][2].Cnt, ' ', Rec.arr[1][0].C, ' ', Rec.arr[0][1].C);
 WriteLn(r.n[0][1].C, ' ', a[1].arr[1][0].C, ' ', c.F[0][0].C, ' ', c.P[2].C, ' ', c.P[2][1][1].C, ' ', p^[0].C, ' ', f()[2].C, ' ', It[0][1].K[2].C);
 It[1] := Mk(77); It()[1][0] := Mk(78); Rec.n[1][0][2] := Mk(79); WriteLn(keep[1].C, ' ', keep[1][0].C, ' ', keep[1][0][2].C, ' ', keep.K[1].K[0].K[2].C);
 It[1].C := 5; It.K[1][0].C := It[1].C + 1; Rec.n[0].C := 9; c.P[2].C := 8; p^[3].C := 7; WriteLn(It[1].C, ' ', It[1][0].C, ' ', keep[0].C, ' ', c.P[2].C, ' ', Rec.arr[0].C);
 with It[1] do begin C := C + 1; WriteLn(C, ' ', K[0].C); end; c.Free;
end;
begin Go; keep := nil; WriteLn(made, ' ', dead); end.
