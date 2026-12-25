{ copied and released with the record; P2 used a freed object before }
{$mode objfpc}{$H+}
type TK = class(TInterfacedObject) destructor Destroy; override; end; TA = array[0..1] of IInterface; R = record a: TA; end;
destructor TK.Destroy; begin Write('~'); inherited; end;
procedure P1; var x, y: TA; begin x[1] := TK.Create; y := x; x[1] := nil; Write('.'); end;
procedure P2; var x, y: R; begin x.a[1] := TK.Create; y.a := x.a; x.a[1] := nil; Write('.'); end;
procedure P3; var x, y: R; begin x.a[1] := TK.Create; y := x; x.a[1] := nil; Write('.'); end;
procedure P4; var x: array of R; begin SetLength(x, 2); x[0].a[1] := TK.Create; x[1] := x[0]; SetLength(x, 1); Write('.'); end;
procedure P5; var x: array of R; begin SetLength(x, 2); x[0].a[1] := TK.Create; x[1].a := x[0].a; SetLength(x, 1); Write('.'); end;
procedure P6; var x: array of R; begin SetLength(x, 1); x[0].a[1] := TK.Create; SetLength(x, 3); SetLength(x, 1); Write('.'); end;
begin P1; WriteLn; P2; WriteLn; P3; WriteLn; P4; WriteLn; P5; WriteLn; P6; WriteLn; end.
