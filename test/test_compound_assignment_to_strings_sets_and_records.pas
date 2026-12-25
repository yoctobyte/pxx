{ a += e where a is a string, set, record or array element. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TR = record x: Integer; class operator + (const a, b: TR): TR; class operator + (const a: TR; b: Integer): TR; end;
  TS = set of 0..20; TA = array of Integer; TO1 = class F: string; N: Integer; D: Double; A: array[0..3] of string; R: TR; function GetP: Integer; procedure SetP(v: Integer); property P: Integer read GetP write SetP; property Q: string read F write F; end;
class operator TR.+ (const a, b: TR): TR; begin Result.x := a.x + b.x; end; class operator TR.+ (const a: TR; b: Integer): TR; begin Result.x := a.x + b * 100; end;
function TO1.GetP: Integer; begin Result := N; end; procedure TO1.SetP(v: Integer); begin N := v; end;
var cnt: Integer; function Nx: Integer; begin Inc(cnt); Result := cnt; end;
var s: string; w: UnicodeString; ws: WideString; ss: string[10]; sh: ShortString; o: TO1; r: TR; st: TS; d: Double; sg: Single; i: Integer; b: Byte; q: Int64; pp: ^string; pc: PChar; c: Currency; v: Variant; a: TA; ar: array[1..3] of string; ps: ^TR; u: Utf8String; rs: RawByteString;
procedure VarP(var x: string; var y: UnicodeString; out z: Integer; const k: string); begin x += k; x += 'v'; y += 'q'; y += k; z := 3; z += 4; z *= 2; z -= 1; end;
begin
  s := 'a'; s += 'b'; s += 'cd'; s += s; s += Chr(48 + 1); WriteLn(s); w := 'w'; w += 'x'; w += s; WriteLn(w); ws := 'y'; ws += 'z'; WriteLn(ws); ss := 'abc'; ss += 'def'; ss += 'ghijkl'; WriteLn(ss); sh := ''; sh += 'q'; sh += ss; WriteLn(sh); u := 'u'; u += 'v'; rs := 'r'; rs += 's'; WriteLn(u, rs);
  o := TO1.Create; o.F := 'f'; o.F += 'g'; o.F += 'h'; Nx; o.A[1] += 'one'; Nx; o.A[2] += 'two'; o.A[1] += '!'; WriteLn(o.F, o.A[1], o.A[2], cnt); o.N += 5; o.D += 1.5; o.D *= 2; o.D /= 4; WriteLn(o.N, o.D:0:3); o.R.x := 1; o.R += o.R; o.R += 2; WriteLn(o.R.x);
  r.x := 3; r += r; r += 1; WriteLn(r.x); ps := @r; ps^ += r; WriteLn(r.x); st := [1]; st += [2, 3]; st -= [1]; st *= [2, 9]; for i in st do Write(i, ' '); WriteLn;
  d := 1; d += 2; d -= 0.5; d *= 3; d /= 2; sg := 1; sg += 0.25; sg /= 2; WriteLn(d:0:3, sg:0:3); b := 250; b += 10; q := 1; q += 5000000000; q *= 2; WriteLn(b, ' ', q); pp := @s; pp^ += '^'; WriteLn(s); pc := 'hello'; pc += 2; WriteLn(pc); c := 1.5; c += 1; c *= 2; WriteLn(c:0:2);
  ar[2] := 'x'; ar[2] += 'y'; Nx; ar[3] += 'z'; WriteLn(ar[2], ar[3], cnt); VarP(s, w, i, 'K'); WriteLn(s, w, i); VarP(ar[1], w, i, ar[2]); WriteLn(ar[1]); o.Free;
end.
