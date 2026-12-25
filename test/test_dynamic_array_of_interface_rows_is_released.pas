{$mode objfpc}{$H+}
type TIR = array[0..1] of IInterface; TK = class(TInterfacedObject) destructor Destroy; override; end;
destructor TK.Destroy; begin Write('~'); inherited; end;
procedure P1; var a: array of TIR; begin SetLength(a, 1); a[0][1] := TK.Create; Write('.'); end;
procedure P2; var a: array of TIR; begin SetLength(a, 2); a[0][1] := TK.Create; a[1] := a[0]; Write('.'); end;
procedure P3; var a: array of TIR; begin SetLength(a, 1); a[0][1] := TK.Create; SetLength(a, 2);Write('.'); end;
procedure P4; var a: array of TIR; begin SetLength(a, 2); a[0][1] := TK.Create; a[1] := a[0]; SetLength(a, 1);Write('.'); end;
begin P1; WriteLn; P2; WriteLn; P3; WriteLn; P4; WriteLn; end.
