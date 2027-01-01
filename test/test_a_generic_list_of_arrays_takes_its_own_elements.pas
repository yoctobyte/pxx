program test_a_generic_list_of_arrays_takes_its_own_elements; {$mode objfpc}
var kase: Integer;
type TE = (e0, e1); TD = array of Single; generic TH<T> = class l: array of T; procedure add(const x: T); procedure ad2(x: T); function at(i: Integer): T; function gt: T; property it[i: Integer]: T read at; default; property v: T read gt; end; H = specialize TH<TD>;
procedure TH.add(const x: T); begin setlength(l, length(l) + 1); l[high(l)] := x; end; procedure TH.ad2(x: T); begin add(x); end; function TH.at(i: Integer): T; begin result := l[i]; end; function TH.gt: T; begin result := l[0]; end;
var q: H; a: TD; var i: Integer; procedure w(const x: TD); begin write(length(x)); end;
procedure main;
begin case kase of 0: q.add(q[0]); 1: q.add(q.at(0)); 2: q.ad2(q[0]); 3: q.add(q.v); 4: q.ad2(q.it[1]); 5: write(1); 6: q.add(copy(q[0])); end; writeln;
end;
begin q := H.Create; setlength(a, 2); q.add(a); q.ad2(a);
  for kase := 0 to 6 do main;
end.
