{ Free releases an interface held in a record field. }
program wa1;
{$mode objfpc}{$H+}
uses SysUtils, Classes;
type
  { interfaces in every place a value can go }
  IVal = interface ['{A1B2C3D4-0000-1111-2222-333344445555}'] function Get: Integer; end;
  TVal = class(TInterfacedObject, IVal) V: Integer; constructor Create(a: Integer); destructor Destroy; override; function Get: Integer; end;
  TRec = record I: IVal; N: Integer; end; TArrI = array of IVal; TFix = array[0..1] of IVal; TRecArr = array of TRec;
  TFac = function(a: Integer): IVal; TOwn = class private FI: IVal; FR: TRec; FA: TArrI; function GetIt(k: Integer): IVal; procedure SetIt(k: Integer; const v: IVal); public property It[k: Integer]: IVal read GetIt write SetIt; default; property I: IVal read FI write FI; property R: TRec read FR write FR; end;
var Live: Integer = 0;
constructor TVal.Create(a: Integer); begin V := a; Inc(Live); end; destructor TVal.Destroy; begin Dec(Live); inherited; end; function TVal.Get: Integer; begin Exit(V); end;
function TOwn.GetIt(k: Integer): IVal; begin if k > High(FA) then Exit(nil) else Exit(FA[k]); end; procedure TOwn.SetIt(k: Integer; const v: IVal); begin if k > High(FA) then SetLength(FA, k + 1); FA[k] := v; end;
function Mk(a: Integer): IVal; begin Result := TVal.Create(a); end; function MkR(a: Integer): TRec; begin Result.I := Mk(a); Result.N := a; end;
function MkA(n: Integer): TArrI; var i: Integer; begin SetLength(Result, n); for i := 0 to n - 1 do Result[i] := Mk(i); end;
function MkF: TFix; begin Result[0] := Mk(50); Result[1] := Result[0]; end;
function Pick(const a: TArrI; k: Integer): IVal; begin Exit(a[k]); end; function Same(x: IVal): IVal; begin x := x; Exit(x); end;
function Swap2(var a, b: IVal): Boolean; var t: IVal; begin t := a; a := b; b := t; Exit(a <> b); end; procedure Zap(out a: IVal); begin end;
function Sum(const a: array of IVal): Integer; var x: IVal; begin Result := 0; for x in a do if x <> nil then Inc(Result, x.Get); end;
function Early(n: Integer): IVal; var l: IVal; begin l := Mk(n); try if n > 5 then Exit(l); Result := Mk(1); finally l := nil; end; end;
procedure Boom; var a: IVal; r: TRec; begin a := Mk(1); r := MkR(2); raise Exception.Create('b'); end;
procedure T0; var a, b: IVal; r, q: TRec; o: TOwn; begin o := TOwn.Create; q := MkR(3); o.FR := q; o.Free; end;
procedure T1; var a, b: IVal; r, q: TRec; o: TOwn; begin o := TOwn.Create; q := MkR(3); o.R := q; o.Free; end;
procedure T2; var a, b: IVal; r, q: TRec; o: TOwn; begin o := TOwn.Create; o.FR.I := Mk(3); o.Free; end;
procedure T3; var a, b: IVal; r, q: TRec; o: TOwn; begin o := TOwn.Create; o.FI := Mk(3); o.Free; end;
procedure T4; var a, b: IVal; r, q: TRec; o: TOwn; begin o := TOwn.Create; o.FR := MkR(3); Write(o.FR.I.Get); o.Free; end;
procedure T5; var a, b: IVal; r, q: TRec; o: TOwn; begin o := TOwn.Create; o.FR := MkR(3); Write(o.R.I.Get); o.Free; end;
procedure T6; var a, b: IVal; r, q: TRec; o: TOwn; begin o := TOwn.Create; o.FR := MkR(3); a := o.R.I; a := nil; o.Free; end;
begin T0; WriteLn(' #0 ', Live); Live := 0; T1; WriteLn(' #1 ', Live); Live := 0; T2; WriteLn(' #2 ', Live); Live := 0; T3; WriteLn(' #3 ', Live); Live := 0; T4; WriteLn(' #4 ', Live); Live := 0; T5; WriteLn(' #5 ', Live); Live := 0; T6; WriteLn(' #6 ', Live); Live := 0; end.
