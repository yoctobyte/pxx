{ FPC's Null is its own variant kind, distinct from Unassigned: VarType 1,
  VarIsNull without VarIsEmpty, ordering Unassigned < Null < any value,
  arithmetic that yields Null (Unassigned wins) and three-valued `and`/`or`
  are fpc 3.2.2's. One deliberate difference (owner, 2026-12-10: "keep the
  meta and convert on request"): a conversion of Null to text, a number or a
  Boolean -- writeln included -- is quiet ('', 0, False) where fpc raises
  EVariantTypeCastError. feature-a-a-variant-has-no-null-tag }
program a_variant_null_is_not_unassigned;
{$mode objfpc}
uses variants, sysutils;
var v, u, r: Variant; s: string; one, zero, three, mfive: longint;
procedure T(const what: string; const x: Variant);
begin
  if VarIsNull(x) then writeln(what, ': Null')
  else if VarIsEmpty(x) then writeln(what, ': Unassigned')
  else writeln(what, ': ', VarType(x), ' ', x);
end;
begin
  one := 1; zero := 0; three := 3; mfive := -5;
  v := Null; u := Unassigned;
  writeln(VarType(v), ' ', VarIsNull(v), ' ', VarIsEmpty(v), ' ', VarIsClear(v));
  writeln(VarType(u), ' ', VarIsNull(u), ' ', VarIsEmpty(u), ' ', VarIsClear(u));
  try writeln('[', v, ']'); except on e: Exception do writeln('writeln(Null) raises ', e.ClassName); end;
  writeln('[', u, '] [', VarToStr(v), '] [', VarToStr(u), '] [', VarToStrDef(v, 'D'), '] [', VarToStrDef(u, 'D'), ']');
  r := v + one; T('Null+1', r);
  r := one * v; T('1*Null', r);
  r := v + v; T('Null+Null', r);
  r := v + 'a'; T('Null+str', r);
  r := u + one; T('U+1', r);
  r := v + u; T('Null+U', r);
  r := u + v; T('U+Null', r);
  r := v / 2.0; T('Null/2.0', r);
  r := -v; T('-Null', r);
  r := not v; T('not Null', r);
  r := v and True; T('Null and True', r);
  r := v or True; T('Null or True', r);
  r := v or False; T('Null or False', r);
  r := v and False; T('Null and False', r);
  r := True or v; T('True or Null', r);
  r := False and v; T('False and Null', r);
  r := v xor True; T('Null xor True', r);
  r := v or three; T('Null or 3', r);
  r := v or zero; T('Null or 0', r);
  r := v and zero; T('Null and 0', r);
  r := v and three; T('Null and 3', r);
  r := one or v; T('1 or Null', r);
  r := v or 1.5; T('Null or 1.5', r);
  writeln('= ', v = v, ' ', v = one, ' ', v <> one, ' ', v = u, ' ', u = u, ' ', u = zero);
  writeln('< ', v < mfive, ' ', v > mfive, ' ', u < mfive, ' ', u < v, ' ', v <= u, ' ', v < 'a', ' ', mfive < v, ' ', v >= v, ' ', v < v);
  writeln('cmp ', Ord(VarCompareValue(v, one)), ' ', Ord(VarCompareValue(v, v)), ' ', Ord(VarCompareValue(v, u)));
  try s := v; writeln('s:=Null [', s, ']'); except on e: Exception do writeln('s:=Null raises ', e.ClassName); end;
  try writeln(Integer(v)); except on e: Exception do writeln('i:=Null raises ', e.ClassName); end;
  try writeln(Double(v)); except on e: EVariantError do writeln('d:=Null raises ', e.ClassName, ' (an EVariantError)'); end;
  try writeln(Boolean(v)); except on e: Exception do writeln('b:=Null raises ', e.ClassName); end;
  s := u; writeln('s:=U [', s, '] ', Integer(u));
  v := one; T('after 1', v); v := Null; T('Null again', v); v := Unassigned; T('back to U', v);
end.
