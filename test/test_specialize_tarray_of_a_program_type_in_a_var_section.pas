program test_specialize_tarray_of_a_program_type_in_a_var_section;
{ `var v: specialize TArray<TE>` for a PROGRAM-declared TE was `unknown type:
  TE`, reported against builtin/sysgenerics.pas: TArray is ambient, so its
  minted alias was declared just after the program header, before TE existed.
  The same specialization in a TYPE section worked. Every argument kind, a
  global var, a second var section, a local var, and the same
  tuple used twice.
  bug-p-specialize-tarray-of-a-program-type-in-a-var-section-is-an-unknown-type }
{$mode objfpc}
type
  TE = (eA, eB, eC);
  TR = record a: LongInt; end;
  TSet = set of TE;
  TSub = 1..9;
  TLA = array of LongInt;

var
  ve: specialize TArray<TE>;
  vr: specialize TArray<TR>;
  vs: specialize TArray<TSet>;
  vsub: specialize TArray<TSub>;
  vla: specialize TArray<TLA>;
  ve2: specialize TArray<TE>;


var
  late: specialize TArray<TR>;

procedure Local;
var lv: specialize TArray<TE>;
begin
  SetLength(lv, 4); lv[3] := eC;
  write('local ', Length(lv), ' ', Ord(lv[3]), ' ');
end;

begin
  SetLength(ve, 2); ve[1] := eB;
  SetLength(vr, 1); vr[0].a := 7;
  SetLength(vs, 1); vs[0] := [eA, eC];
  SetLength(vsub, 3); vsub[2] := 9;
  SetLength(vla, 2); SetLength(vla[1], 5);
  ve2 := ve;
  SetLength(late, 2); late[1].a := 11;
  write(Length(ve), ' ', Ord(ve[1]), ' ', vr[0].a, ' ', eC in vs[0], ' ',
        vsub[2], ' ', Length(vla[1]), ' ', Length(ve2), ' ',
        late[1].a, ' ');
  Local;
  writeln;
end.
