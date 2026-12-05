{ A user `operator :=` converts a METHOD call's argument, as it converts a
  free routine's (implicit_operator_converts_a_call_argument): a class, class
  method, record method, `with`, virtual and inherited method, a by-value
  record over 8 bytes taking an expression, and the overload choice -- a
  built-in conversion still wins (`pick(7)` takes Int64), and the candidate
  the operator makes acceptable is the one that runs (`f(7)` against
  `f(string)` and `f(TCE)`). Output is fpc 3.2.2's.
  feature-p-an-implicit-conversion-operator-applies-to-a-call-argument }
{$mode objfpc}{$modeswitch advancedrecords}
program implicit_operator_converts_a_method_argument;
type
  TCE = record v: int64; neg: boolean; end;
  TTag = record name: string; n: longint; end;
  TBox = class
    procedure show(const c: TCE);
    procedure pick(x: int64); overload;
    procedure pick(const c: TCE); overload;
    procedure take(c: TCE);
    function twice(const c: TCE): int64;
    class procedure cshow(const c: TCE);
    procedure f(const s: string); overload;
    procedure f(const c: TCE); overload;
    procedure v(const c: TCE); virtual;
    procedure tag(t: TTag);
  end;
  TBox2 = class(TBox)
    procedure v(const c: TCE); override;
  end;
  TRec = record
    procedure show(const c: TCE);
  end;

operator := (i: int64): TCE;
begin
  result.v := i; result.neg := i < 0;
end;

operator := (i: longint): TTag;
begin
  str(i, result.name); result.name := 'tag' + result.name; result.n := i;
end;

procedure TBox.show(const c: TCE); begin writeln('box ', c.v, ' ', c.neg); end;
procedure TBox.pick(x: int64); begin writeln('int ', x); end;
procedure TBox.pick(const c: TCE); begin writeln('tce ', c.v); end;
procedure TBox.take(c: TCE); begin writeln('take ', c.v); end;
function TBox.twice(const c: TCE): int64; begin result := c.v * 2; end;
class procedure TBox.cshow(const c: TCE); begin writeln('class ', c.v); end;
procedure TBox.f(const s: string); begin writeln('str ', s); end;
procedure TBox.f(const c: TCE); begin writeln('f tce ', c.v); end;
procedure TBox.v(const c: TCE); begin writeln('base ', c.v); end;
procedure TBox.tag(t: TTag); begin writeln(t.name, ' ', t.n); end;
procedure TBox2.v(const c: TCE); begin writeln('derived ', c.v); inherited v(c.v + 1); end;
procedure TRec.show(const c: TCE); begin writeln('rec ', c.v); end;

var b: TBox; r: TRec; l: longint; i: longint;
begin
  b := TBox.Create;
  l := -42;
  b.show(l);
  b.show(7);
  b.pick(7);
  b.take(l + 1);
  writeln(b.twice(21) + 1);
  TBox.cshow(5);
  r.show(l * 2);
  with b do show(3);
  b.f(7);
  b.f('seven');
  b.v(10);
  for i := 1 to 3 do b.tag(i * 100);
  b.Free;
  b := TBox2.Create;
  b.v(l);
  b.Free;
end.
