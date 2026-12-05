{ A statement headed by a cast to a named ARRAY type stores through the
  reinterpreted bytes: `t4(x)[1] := 9`, and FPC entfile.pas:376's
  `entryreal_bytes(result)[i] := entryreal_bytes(d)[high(entryreal_bytes)-i]`
  with the type local to the function and sized by `sizeof` of a parameter.
  Output is fpc 3.2.2's. bug-p-a-statement-headed-by-an-array-type-cast-is-undefined }
program array_type_cast_as_a_statement_target;
{$mode objfpc}
type
  t4 = array[0..3] of byte;
  tw = array[1..2] of word;

function SwapEndian8(d: double): double;
type
  tb = array[0..sizeof(d)-1] of byte;
var
  i: 0..sizeof(d)-1;
begin
  for i := low(tb) to high(tb) do
    tb(result)[i] := tb(d)[high(tb) - i];
end;

{ the same local type NAME, another size: a cast must not reach the other
  function's row }
function SwapEndian2(w: word): word;
type
  tb = array[0..sizeof(w)-1] of byte;
begin
  tb(result)[0] := tb(w)[1];
  tb(result)[1] := tb(w)[0];
end;

var x: longint; d, e: double; k: longint; y: t4;
begin
  x := $01020304;
  t4(x)[1] := 9;
  writeln(x, ' ', t4(x)[1]);
  tw(x)[2] := $0A0B;
  writeln(x);
  for k := 0 to 3 do t4(x)[k] := k + 1;
  writeln(x);
  d := 1.5;
  e := SwapEndian8(d);
  writeln(SwapEndian8(e):0:2, ' ', e <> d);
  writeln(SwapEndian2($1234) = $3412);
  { a variable of the array type, declared after casts to it, is the array }
  y[0] := 7; y[3] := 8;
  writeln(SizeOf(y), ' ', y[0] + y[3], ' ', t4(x)[0]);
end.
