{ A function returning a record, called with a static array as an open-array
  `var` argument. The IR parks the call's result in a record temp while the
  array is copied back, then copies the temp into the destination. wasm32
  refused that temp ("slot has no wasm value type") and dropped the whole
  body as `unreachable`, so the program trapped. Every target must print the
  same: the result's fields, the managed field, and what the callee wrote
  through the array. }
program test_a_a_record_result_survives_an_open_array_copy_back;
type
  R = record
    neg: Boolean;
    n: Integer;
    l: array of Int64;
  end;

function K(n: Integer; var q: array of R; var np: Integer): R;
var i: Integer;
begin
  K.neg := n > 1;
  K.n := n * 10 + Length(q);
  SetLength(K.l, 2);
  K.l[0] := n; K.l[1] := n * n;
  for i := 0 to High(q) do q[i].n := i + n;
  Inc(np);
end;

function J(n: Integer): R;
var pw: array[0..3] of R; np, i, s: Integer;
begin
  np := 0;
  for i := 0 to 3 do pw[i].n := 0;
  J := K(n, pw, np);
  s := 0;
  for i := 0 to 3 do s := s + pw[i].n;
  J.n := J.n + s * 1000 + np * 100000;
end;

function Sum(var a: array of Integer): Integer;
var i: Integer;
begin
  Sum := 0;
  for i := 0 to High(a) do begin Sum := Sum + a[i]; a[i] := -a[i]; end;
end;

function M(var a: array of Integer): R;
begin
  M.neg := Sum(a) > 5;
  M.n := a[0];
end;

var x: R; v: array[0..2] of Integer;
begin
  x := J(3);
  writeln(x.neg, ' ', x.n, ' ', Length(x.l), ' ', x.l[0], ' ', x.l[1]);
  x := J(1);
  writeln(x.neg, ' ', x.n, ' ', x.l[1]);
  v[0] := 1; v[1] := 2; v[2] := 4;
  x := M(v);
  writeln(x.neg, ' ', x.n, ' ', v[1]);
end.
