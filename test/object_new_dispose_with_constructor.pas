{ The extended New/Dispose forms on an old-style (VMT-less) object:
  `New(p, Init(..))` allocates and runs the constructor, freeing and
  niling p when it calls Fail; `New(PType, Init(..))` is the function
  form; `Dispose(p, Done)` runs the destructor first. Output is fpc 3.2.2's.
  feature-p-legacy-value-object-types }
program object_new_dispose_with_constructor;
{$mode objfpc}{$H+}
uses SysUtils;
type
  PCounter = ^TCounter;
  TCounter = object
    n: longint;
    name: AnsiString;
    constructor Init(start: longint);
    constructor Load(const s: AnsiString);
    destructor Done;
    procedure Bump;
  end;
var log: AnsiString;
constructor TCounter.Init(start: longint);
begin
  if start < 0 then Fail;
  n := start;
  name := 'c' + IntToStr(start);
  log := log + 'I' + IntToStr(start) + ' ';
end;
constructor TCounter.Load(const s: AnsiString);
begin
  name := s; n := Length(s);
end;
destructor TCounter.Done;
begin
  log := log + 'D' + name + ' ';
end;
procedure TCounter.Bump;
begin
  Inc(n);
end;
var p, q, r: PCounter; i: longint;
begin
  New(p, Init(5));
  p^.Bump;
  writeln(p^.n, ' ', p^.name);
  New(q, Init(-1));
  writeln(q = nil);
  r := New(PCounter, Load('abcd'));
  writeln(r^.n, ' ', r^.name);
  r := New(PCounter, Init(-3));
  writeln(r = nil);
  Dispose(p, Done);
  for i := 1 to 3000 do
  begin
    New(p, Init(i));
    Dispose(p, Done);
    New(q, Init(-i));        { Fail: the block goes back and q is nil }
    if q <> nil then writeln('not nil');
  end;
  writeln(Length(log));
  writeln(Copy(log, 1, 20));
end.
