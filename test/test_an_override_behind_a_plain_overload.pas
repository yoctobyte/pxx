{ an override whose first overload is not virtual }
{$mode objfpc}{$H+}
uses Classes;
type TV = (v1, v2, v3); TEl = class; TCl = class of TEl; TEl = class N: string; end; TPos = record F: string; R, C: Cardinal; end;
TCo = class function CE(A: TCl; const N: String; P: TEl; const S: String; L: Integer): TEl; overload; function CE(A: TCl; const N: String; P: TEl; V: TV; const S: String; L: Integer): TEl; overload; virtual; abstract; function CE(A: TCl; const N: String; P: TEl; V: TV; const Q: TPos; T: TFPList = nil): TEl; overload; virtual; end;
TEn = class(TCo) function CE(A: TCl; const N: String; P: TEl; V: TV; const S: String; L: Integer): TEl; override; end;
function TCo.CE(A: TCl; const N: String; P: TEl; const S: String; L: Integer): TEl; begin Result := CE(A, N, P, v1, S, L); end;
function TCo.CE(A: TCl; const N: String; P: TEl; V: TV; const Q: TPos; T: TFPList): TEl; begin Result := CE(A, N, P, V, Q.F, Q.R); end;
function TEn.CE(A: TCl; const N: String; P: TEl; V: TV; const S: String; L: Integer): TEl; begin Result := A.Create; Result.N := N + S; WriteLn(Ord(V), L); end;
var e: TEn; q: TPos; begin e := TEn.Create; WriteLn(e.CE(TEl, 'a', nil, 'b', 3).N); q.F := 'z'; q.R := 8; WriteLn(TCo(e).CE(TEl, 'a', nil, v3, q).N); end.
