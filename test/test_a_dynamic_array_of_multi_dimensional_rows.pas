program test_a_dynamic_array_of_multi_dimensional_rows;
{$mode objfpc}
{ A dynamic array whose element is a fixed array of two or more dimensions, and
  arrays in arrays as record fields: every element has its own place, and
  Low, High, Length and SizeOf answer for the array that is named. }
type
  T5 = array[1..5] of Word;
  T23 = array[2..3, 4..6] of LongInt;
  TDW = array of Word;
  TRows = array of T23;
  TRec = record A: Byte; B: array[2..6] of Word; S: array[1..2] of string[4]; end;
  TNest = record
    A: Byte;
    N: array[3..4] of T5;
    I: array[0..2] of array[1..2] of Word;
    G: array[5..7, 1..3] of Byte;
    D: array of TDW;
    W: array[1..2] of array of TDW;
    Z: Byte;
  end;
  TObj = class
    F: array[3..8] of Word;
    H: T23;
    procedure Show;
  end;
var
  h: array of array[1..2, 3..5] of LongInt;
  nm: TRows;
  rr: array of array[0..1] of T5;
  d3: array of array[1..2, 2..3, 0..1] of Byte;
  m: array of array[1..2] of TRec;
  v: array[1..4] of array of Byte;
  e: array of T5;
  ks: array[4..5] of TNest;
  F: array[0..99] of Byte;
  q: TNest; o: TObj; row: T23; p: ^LongInt;
  fr: array[0..1] of T23; f5: array[1..3] of T5; big1: array[0..29999] of LongInt;
  cp, cq: TRows; ce: array of T5;
  i, j, k, l, bad: LongInt;

procedure TObj.Show;
begin
  writeln('own ', High(F), ' ', Low(F), ' ', Length(F), ' ', SizeOf(F), ' ', High(H), ' ', Low(H), ' ', SizeOf(H[2]));
end;

function Make: TRows;
begin
  SetLength(Make, 2);
  Make[1][3, 6] := 5; Make[1][2][4] := 6; Make[0][2, 5] := 7;
end;

procedure Fixed(a: array of T23; b: T23; const c: T5);
begin
  writeln('par ', a[1][3, 6], ' ', a[1, 2, 4], ' ', High(a[0]), ' ', Low(a[0]), ' ', High(a[0][2]), ' ',
    High(b), ' ', Low(b), ' ', Length(b), ' ', High(b[2]), ' ', High(c), ' ', Low(c), ' ', Length(c), ' ', SizeOf(a[0]));
end;

procedure ByValue(a: array of T23; b: array of T5);
begin
  writeln('val ', High(a), ' ', a[1][3, 6], ' ', High(b), ' ', b[High(b)][5]);
  a[1][3, 6] := 1; b[0][1] := 1;
end;

procedure Big(const a: array of LongInt; b: array of LongInt; var c: array of LongInt);
begin
  writeln('big ', High(a), ' ', a[High(a)], ' ', High(b), ' ', b[High(b)], ' ', Length(c), ' ', c[High(c)]);
  b[1] := -1; c[2] := -2;
end;

procedure Fill(var a: T23);
begin a[2, 4] := 77; a[3, 6] := 78; end;

begin
  bad := 0;
  SetLength(h, 3);
  for i := 0 to 2 do for j := 1 to 2 do for k := 3 to 5 do h[i][j, k] := i * 100 + j * 10 + k;
  for i := 0 to 2 do for j := 1 to 2 do for k := 3 to 5 do
    if (h[i][j][k] <> i * 100 + j * 10 + k) or (h[i, j, k] <> h[i][j, k]) then Inc(bad);
  SetLength(rr, 3);
  for i := 0 to 2 do for j := 0 to 1 do for k := 1 to 5 do rr[i, j, k] := i * 100 + j * 10 + k;
  for i := 0 to 2 do for j := 0 to 1 do for k := 1 to 5 do if rr[i][j][k] <> i * 100 + j * 10 + k then Inc(bad);
  SetLength(d3, 2);
  for i := 0 to 1 do for j := 1 to 2 do for k := 2 to 3 do for l := 0 to 1 do d3[i][j, k][l] := i * 50 + j * 10 + k * 2 + l;
  for i := 0 to 1 do for j := 1 to 2 do for k := 2 to 3 do for l := 0 to 1 do
    if d3[i, j, k, l] <> i * 50 + j * 10 + k * 2 + l then Inc(bad);
  SetLength(m, 3);
  for i := 0 to 2 do for j := 1 to 2 do for k := 2 to 6 do m[i][j].B[k] := i * 100 + j * 10 + k;
  for i := 0 to 2 do for j := 1 to 2 do for k := 2 to 6 do if m[i, j].B[k] <> i * 100 + j * 10 + k then Inc(bad);
  writeln('bad ', bad);

  nm := Make;
  row := nm[1]; nm[0] := row; Fill(nm[1]); Inc(nm[0][3, 6], 3); p := @nm[0][2, 5]; p^ := 9;
  writeln(nm[0][3, 6], ' ', nm[0][2, 4], ' ', nm[0, 2, 5], ' ', nm[1][2, 4], ' ', nm[1][3, 6]);
  SetLength(e, 1);
  Fixed(nm, row, e[0]);

  fr[1][3, 6] := 18; fr[1, 3][5] := 17; fr[0][2, 4] := 16; f5[3][5] := 35; e[0][5] := 55;
  ByValue(fr, f5); ByValue(nm, e); Fixed(fr, row, f5[1]);
  writeln(fr[1][3, 6], ' ', fr[1][3][5], ' ', nm[1][3, 6], ' ', e[0][1]);
  for i := 0 to 29999 do big1[i] := i;
  for i := 1 to 2 do Big(big1, big1, big1);
  writeln(big1[1], ' ', big1[2]);

  cp := Copy(nm); cp[1][3, 6] := 1; cq := Copy(nm, 1, 1);
  writeln('copy ', Length(cp), ' ', cp[0][3, 6], ' ', cp[1][2, 4], ' ', nm[1][3, 6], ' ', Length(cq), ' ', cq[0][3, 6]);
  SetLength(ce, 3);
  for i := 0 to 2 do for j := 1 to 5 do ce[i][j] := i * 10 + j;
  Insert(f5[3], ce, 0); Delete(ce, 1, 2);
  write('edit ', Length(ce));
  for i := 0 to High(ce) do for j := 1 to 5 do write(' ', ce[i][j]);
  ce := Concat(ce, ce);
  writeln(' ', Length(ce), ' ', ce[3][5], ' ', ce[2][1]);

  q.A := 1; q.Z := 2;
  for i := 3 to 4 do for j := 1 to 5 do q.N[i][j] := i * 10 + j;
  for i := 0 to 2 do for j := 1 to 2 do q.I[i, j] := i * 10 + j;
  for i := 5 to 7 do for j := 1 to 3 do q.G[i, j] := i * 10 + j;
  SetLength(q.D, 2); SetLength(q.D[1], 3); q.D[1][2] := 12; q.D[1, 0] := 10;
  SetLength(q.W[2], 2); SetLength(q.W[2][1], 4); q.W[2][1][3] := 13;
  writeln(q.A, q.Z, ' ', q.N[3, 1], ' ', q.N[4][5], ' ', q.I[0][1], ' ', q.I[2, 2], ' ', q.G[5, 1], ' ', q.G[7][3],
    ' ', q.D[1][2] + q.D[1][0], ' ', q.W[2][1][3], ' ', Length(q.W[1]), Length(q.W[2]), Length(q.W[2][1]));

  SetLength(v[2], 3);
  writeln('hi ', High(h[0]), ' ', High(h[0][1]), ' ', High(d3[0]), ' ', High(d3[0][1]), ' ', High(d3[0][1, 2]), ' ', High(m[0]), ' ',
    High(m[0][1].B), ' ', High(v[2]), ' ', High(q.N), ' ', High(q.N[3]), ' ', High(q.G), ' ', High(q.G[5]), ' ', High(ks[4].N), ' ', High(e[0]));
  writeln('lo ', Low(h[0]), ' ', Low(h[0][1]), ' ', Low(d3[0]), ' ', Low(d3[0][1]), ' ', Low(d3[0][1, 2]), ' ', Low(m[0]), ' ',
    Low(m[0][1].B), ' ', Low(v[2]), ' ', Low(q.N), ' ', Low(q.N[3]), ' ', Low(q.G), ' ', Low(q.G[5]), ' ', Low(ks[4].N), ' ', Low(e[0]));
  writeln('len ', Length(h[0]), ' ', Length(h[0][1]), ' ', Length(d3[0]), ' ', Length(q.N), ' ', Length(q.G), ' ', Length(q.G[5]), ' ', Length(m[0][1].S));
  writeln('size ', SizeOf(h[0]), ' ', SizeOf(h[0][1]), ' ', SizeOf(h[0, 1, 3]), ' ', SizeOf(h[0][1][3]), ' ', SizeOf(rr[0]), ' ', SizeOf(rr[0][1]), ' ',
    SizeOf(m[1]), ' ', SizeOf(m[1][2]), ' ', SizeOf(m[1][2].B), ' ', SizeOf(m[1, 2].S[1]), ' ', SizeOf(e[0]), ' ', SizeOf(e[0][1]), ' ', SizeOf(v[2][1]));
  writeln('size ', SizeOf(q.N), ' ', SizeOf(q.N[3]), ' ', SizeOf(q.N[3][1]), ' ', SizeOf(q.I), ' ', SizeOf(q.G[5]), ' ', SizeOf(ks[4].N[3]), ' ',
    SizeOf(v) div SizeOf(Pointer), ' ', SizeOf(v[2]) div SizeOf(Pointer), ' ', SizeOf(q.D[1]) div SizeOf(Pointer), ' ', SizeOf(q.W) div SizeOf(Pointer));
  o := TObj.Create; o.Show; o.Free;
end.
