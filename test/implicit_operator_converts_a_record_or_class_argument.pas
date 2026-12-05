{ A user `operator :=` whose SOURCE is a record or a class converts a call
  argument -- free routine, method, by value or const, from a variable, a
  field or a function result -- and an assignment of one record type to
  another, which used to copy the source's bytes over the destination.
  A same-record argument and an overload that takes the source exactly are
  untouched. Output is fpc 3.2.2's.
  feature-p-an-implicit-conversion-operator-applies-to-a-call-argument }
{$mode objfpc}
program implicit_operator_converts_a_record_or_class_argument;
type
  TA = record x, y: longint; end;
  TB = record s: int64; tag: string; end;
  TC = record x, y: longint; end;      { same layout as TA, no operator }
  THolder = record inner: TA; end;
  TK = class n: longint; end;
  TM = class
    procedure show(const b: TB);
    procedure take(b: TB);
  end;

operator := (const a: TA): TB;
begin
  result.s := a.x + a.y; str(a.x, result.tag); result.tag := 'A' + result.tag;
end;

operator := (k: TK): TB;
begin
  result.s := k.n; result.tag := 'K';
end;

procedure show(const b: TB); begin writeln(b.tag, ' ', b.s); end;
procedure byval(b: TB); begin b.s := b.s * 10; writeln('byval ', b.tag, ' ', b.s); end;
procedure pick(const a: TA); overload; begin writeln('TA ', a.x); end;
procedure pick(const b: TB); overload; begin writeln('TB ', b.s); end;
procedure same(const b: TB); begin writeln('same ', b.tag, ' ', b.s); end;
procedure TM.show(const b: TB); begin writeln('m ', b.tag, ' ', b.s); end;
procedure TM.take(b: TB); begin writeln('mt ', b.tag, ' ', b.s); end;
function mk(x: longint): TA; begin result.x := x; result.y := 1; end;

var
  a: TA; b: TB; c: TC; h: THolder; k: TK; m: TM; i: longint;
begin
  a.x := 3; a.y := 4;
  k := TK.Create; k.n := 9;
  b := a; show(b);
  b := mk(20); show(b);
  show(a);
  show(k);
  show(mk(10));
  h.inner.x := 5; h.inner.y := 6;
  show(h.inner);
  byval(a);
  pick(a);
  b.s := 1; b.tag := 'B';
  same(b);
  m := TM.Create;
  m.show(a);
  m.show(k);
  m.take(h.inner);
  for i := 1 to 200 do show(mk(i * 0));
  c := TC(a);
  writeln(c.x, ' ', c.y);
  m.Free; k.Free;
end.
