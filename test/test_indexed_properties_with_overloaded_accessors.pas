{ indexed properties whose accessors are overloads of one name }
{$mode objfpc}{$H+}
uses SysUtils;
type T = class
  private
  function GetItem(const k: string): string; overload; function GetItem(i: Integer): string; overload;
  procedure SetItem(const k: string; v: Integer); overload; procedure SetItem(i: Integer; v: Integer); overload;
  function GetTwo(a: Integer): Integer; overload; function GetTwo(a, b: Integer): Integer; overload;
  public
  property A[const k: string]: string read GetItem; default; property B[i: Integer]: string read GetItem;
  property C[i: Integer]: Integer write SetItem; property D[const k: string]: Integer write SetItem;
  property E[i, j: Integer]: Integer read GetTwo; property F[i: Integer]: Integer read GetTwo;
  procedure Go;
end;
function T.GetItem(const k: string): string; begin Result := '<' + k + '>'; end; function T.GetItem(i: Integer): string; begin Result := '#' + IntToStr(i); end;
procedure T.SetItem(const k: string; v: Integer); begin WriteLn('s', k, v); end; procedure T.SetItem(i: Integer; v: Integer); begin WriteLn('i', i, ' ', v); end;
function T.GetTwo(a: Integer): Integer; begin Result := a; end; function T.GetTwo(a, b: Integer): Integer; begin Result := a * b; end;
procedure T.Go; begin WriteLn(A['q'], B[7], Self['z']); C[1] := 2; D['x'] := 3; WriteLn(E[2, 3], F[4]); with Self do begin WriteLn(A['q'], B[7]); C[1] := 2; end; end;
var o: T; begin o := T.Create; WriteLn(o['k']); WriteLn(o.A['k']); WriteLn(o.B[3]); o.C[1] := 2; o.D['x'] := 3; WriteLn(o.E[2, 3], o.F[4]); o.Go; end.
