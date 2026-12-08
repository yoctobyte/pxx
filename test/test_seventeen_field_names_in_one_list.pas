program test_seventeen_field_names_in_one_list;
{ more than 16 names in one comma list of a record, an object and a class
  (the name spans were array[0..15], written past their end) }
type
  TRec = record
    a01, a02, a03, a04, a05, a06, a07, a08, a09, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20: Integer;
    tail: Integer;
  end;
  TC = class
    b01, b02, b03, b04, b05, b06, b07, b08, b09, b10, b11, b12, b13, b14, b15, b16, b17, b18: Integer;
  end;
  TOb = object
    c01, c02, c03, c04, c05, c06, c07, c08, c09, c10, c11, c12, c13, c14, c15, c16, c17: Integer;
  end;
var
  r: TRec;
  c: TC;
  o: TOb;
begin
  r.a01 := 1; r.a16 := 16; r.a17 := 17; r.a20 := 20; r.tail := 99;
  WriteLn(r.a01, ' ', r.a16, ' ', r.a17, ' ', r.a20, ' ', r.tail);
  WriteLn(SizeOf(TRec));
  c := TC.Create;
  c.b01 := 1; c.b17 := 17; c.b18 := 18;
  WriteLn(c.b01 + c.b17 + c.b18);
  c.Free;
  o.c01 := 3; o.c17 := 4;
  WriteLn(o.c01 * o.c17);
end.
