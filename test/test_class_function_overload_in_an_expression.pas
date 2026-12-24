{$mode objfpc}
type TM = function(a: Integer): Integer of object; TF = function(a: Integer): Integer;
 TC = class class function K(m: TM): Integer; overload; class function K(f: TF): Integer; overload; class function L(m: string): Integer; overload; class function L(f: Integer): Integer; overload;  class function N(m: TM): Integer; overload; class function N(f: Integer): Integer; overload; end;
class function TC.K(m: TM): Integer; begin Result := 1; end; class function TC.K(f: TF): Integer; begin Result := 2; end;
class function TC.L(m: string): Integer; begin Result := 1; end; class function TC.L(f: Integer): Integer; begin Result := 2; end;
class function TC.N(m: TM): Integer; begin Result := 1; end; class function TC.N(f: Integer): Integer; begin Result := 2; end;
var vf: TF; vm: TM;
begin vf := nil; vm := nil; WriteLn(TC.K(vf), TC.K(vm), TC.L(5), TC.L('x'), TC.N(4), TC.N(vm)); end.
