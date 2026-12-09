{ TObject.FreeInstance overridden: a refcounted class (fpc symbase.pas TSymtable
  shape), a descendant that inherits the override, one that overrides it again
  and chains with inherited, Free through a TObject reference, and a plain
  class beside them. Output is fpc 3.2.2's. The override lives in an
  EXTENDED CLASS DATA block below the VMT (RTTI flatCount bit 25), and the
  compile restarts itself with --free-instance-dispatch once it meets one.
  decide-a-tobject-freeinstance-needs-a-root-slot }
{$mode objfpc}{$H+}
program freeinstance_override_dispatches_on_the_runtime_class;
type
  TRef = class
    refcount: smallint;
    name: string;
    constructor Create(const n: string);
    destructor Destroy; override;
    procedure FreeInstance; override;
    function GetCopy: TRef;
  end;
  TSub = class(TRef)
    extra: string;
  end;
  TSub2 = class(TSub)
    procedure FreeInstance; override;
  end;
  TPlain = class
    s: string;
  end;
var frees: integer = 0;
constructor TRef.Create(const n: string);
begin
  refcount := 1; name := n;
end;
destructor TRef.Destroy;
begin
  if refcount > 1 then exit;
  writeln('destroy ', name);
  inherited Destroy;
end;
procedure TRef.FreeInstance;
begin
  dec(refcount);
  if refcount = 0 then
  begin
    writeln('freeinstance ', name);
    inc(frees);
    inherited FreeInstance;
  end
  else
    writeln('kept ', name, ' rc=', refcount);
end;
function TRef.GetCopy: TRef;
begin
  inc(refcount); result := self;
end;
procedure TSub2.FreeInstance;
begin
  writeln('sub2 freeinstance ', name);
  inherited FreeInstance;
end;
var a, b, c: TRef; o: TObject; s: TSub; s2: TSub2; p: TPlain;
begin
  a := TRef.Create('a');
  b := a.GetCopy;
  TObject(b).Free;
  writeln('a alive: ', a.name, ' rc=', a.refcount);
  a.Free;
  s := TSub.Create('s'); s.extra := 'x';
  o := s;
  o.Free;
  s2 := TSub2.Create('s2');
  c := s2.GetCopy;
  c.Free;
  s2.Free;
  p := TPlain.Create; p.s := 'plain';
  p.Free;
  writeln('frees=', frees);
end.
