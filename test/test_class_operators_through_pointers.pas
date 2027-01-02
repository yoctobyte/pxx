program test_class_operators_through_pointers;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses sysutils;
type
  TF = record n: Integer; class operator Initialize(var a: TF); class operator Finalize(var a: TF); end; PF = ^TF;
  TS = record s: string; i: Integer; end; PS = ^TS; PStr = ^string;
  TC = class f: PF; r: TF; constructor Create; destructor Destroy; override; end;
  generic TBox<T> = class type PT = ^T; var p: PT; n: Integer; constructor Create(c: Integer); destructor Destroy; override; end;
  TN = record q: PF; w: array[0..1] of PF; end;
var c, i: Integer; log: string;
class operator TF.Initialize(var a: TF); begin Inc(c); a.n := c; write('I', c, ' '); end;
class operator TF.Finalize(var a: TF); begin write('F', a.n, ' '); a.n := -1; end;
constructor TC.Create; begin New(f); f^.n := 50; end; destructor TC.Destroy; begin Dispose(f); inherited; end;
constructor TBox.Create(c: Integer); begin n := c; GetMem(p, c * SizeOf(T)); InitializeArray(p, TypeInfo(T), c); end;
destructor TBox.Destroy; begin FinalizeArray(p, TypeInfo(T), n); FreeMem(p); inherited; end;
function NF: PF; begin write('nf '); New(Result); end;
procedure Ex; var p: PF; begin New(p); try raise Exception.Create('e'); finally Dispose(p); end; end;
var o: TC; b: specialize TBox<TF>; bs: specialize TBox<string>; bi: specialize TBox<Integer>; x: TN; p: PF; s: PS;
begin
  o := TC.Create; o.Free; writeln; b := specialize TBox<TF>.Create(3); b.Free; writeln; bs := specialize TBox<string>.Create(2); bs.p[1] := 'abc' + IntToStr(5); writeln(bs.p[0], bs.p[1]); bs.Free; bi := specialize TBox<Integer>.Create(2); bi.Free;
  New(x.q); i := 0; New(x.w[i]); Inc(i); New(x.w[i]); Dispose(x.w[i]); Dispose(x.w[0]); Dispose(x.q); writeln; Dispose(NF); writeln; p := nil; try Ex; except writeln('ex'); end;
  GetMem(s, 2 * SizeOf(TS)); FillChar(s^, 2 * SizeOf(TS), $77); InitializeArray(s, TypeInfo(TS), 2); s[1].s := 'q'; writeln(s[0].s, s[1].s, s[0].i = $77777777); FinalizeArray(s, TypeInfo(TS), 2); writeln(s[1].s = ''); FreeMem(s); c := 0; GetMem(p, 5 * SizeOf(TF)); InitializeArray(@p[1], TypeInfo(TF), c); InitializeArray(@p[1], TypeInfo(TF), c + 2); Finalize(p[1], 2); writeln; FreeMem(p);
end.
