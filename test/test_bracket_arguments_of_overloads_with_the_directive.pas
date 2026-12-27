{ the same with overload }
{$mode objfpc}{$H+}
type TS = set of Byte;
procedure P(const s: string); overload; begin WriteLn('s ', s); end;
procedure P(const s: string; const a: array of Integer); overload; var i: Integer; begin Write('i', Length(a)); for i in a do Write(' ', i); WriteLn; end;
procedure Q(const s: string); overload; begin WriteLn('s ', s); end;
procedure Q(const s: string; const a: array of string); overload; var i: string; begin Write('t', Length(a)); for i in a do Write(' ', i); WriteLn; end;
procedure R(const s: string); overload; begin WriteLn('s ', s); end;
procedure R(const s: string; a: TS); overload; begin WriteLn('set ', 3 in a, 300 in a); end;
function F(const a: array of Integer): Integer; overload; var i: Integer; begin Result := 0; for i in a do Result := Result + i; end;
function F(const a: array of string): Integer; overload; var i: string; begin Result := 0; for i in a do Result := Result + 100 * Length(i); end;
function G(x: Integer): Integer; overload; begin Result := x; end;
function G(const a: array of Integer): Integer; overload; begin Result := Length(a) * 1000; end;
function H(const s: string): string; overload; begin Result := s; end;
function H(const s: string; const a: array of string): string; overload; var i: string; begin Result := s; for i in a do Result := Result + i; end;
begin P('a'); P('b', [1, 2, 300]); Q('c', ['x', 'yy']); Q('d', ['x', 'y']); R('e', [3, 4]); WriteLn(F([1, 2, 3]), ' ', F(['ab', 'c']), ' ', G(5), ' ', G([1, 2])); WriteLn(H('p'), H('q', ['r', 'st'])); end.
