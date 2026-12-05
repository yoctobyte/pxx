{ Four shapes an old-style `object` may NOT have. This is the positive
  control for test_object_value_ctor.pas: that file proves a VMT-less object's
  constructor WORKS, and this one proves the acceptance did not widen to the
  VMT-bearing shapes, which pxx cannot represent.

  Rows 1 and 2 are something fpc compiles and runs. Each is refused because pxx
  lowers `object` as a value type with no VMT, and each message says so and names
  a ticket -- refusing loudly rather than accepting quietly is the whole point.
  Rows 3 and 4 are refused by fpc too ("Expression must be constructor/destructor
  call"): the extended New/Dispose forms are ACCEPTED since 2026-12-05
  (object_new_dispose_with_constructor.pas), and these rows pin that the
  acceptance takes only the right kind of method.

  ONE SOURCE, FOUR COMPILES, SELECTED BY -d. Not four rows in one file, and not
  four files: every one of these diagnostics HALTS, so a single compile can only
  ever report the first of them and the other three rows would be certified by a
  compiler that had stopped before reaching them. Each row must therefore be the
  only row in its run, and the Makefile drives four runs asserting four distinct
  messages and `test ! -e` on each.
  feature-p-legacy-value-object-types }
program test_object_value_ctor_fail;

type
  TBase = object
    X: Integer;
    constructor Init;
    procedure Bump;
{$IFDEF ROW_VIRTUAL}
    procedure Show; virtual;          { row 1: a virtual method needs a VMT }
{$ENDIF}
  end;

{$IFDEF ROW_ANCESTOR}
  TDerived = object(TBase)            { row 2: an ancestor needs a VMT }
    Y: Integer;
  end;
{$ENDIF}

  PBase = ^TBase;

constructor TBase.Init;
begin X := 1; end;

procedure TBase.Bump;
begin Inc(X); end;

{$IFDEF ROW_VIRTUAL}
procedure TBase.Show;
begin WriteLn(X); end;
{$ENDIF}

var
  p: PBase;
begin
{$IFDEF ROW_NEW}
  New(p, Bump);                       { row 3: extended New needs a CONSTRUCTOR }
{$ELSE}
  New(p);
{$ENDIF}
  p^.Init;
{$IFDEF ROW_DISPOSE}
  Dispose(p, Init);                   { row 4: extended Dispose needs a destructor }
{$ELSE}
  Dispose(p);
{$ENDIF}
end.
