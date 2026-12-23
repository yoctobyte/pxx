unit pystar_only_method;
interface
uses pylib;
type
  Lb = class
    function sel(const a: Variant): Variant;
  end;
  Tr = class
    {$PYSTAR} function sel(args: TPyList): Variant;
  end;
implementation
function Lb.sel(const a: Variant): Variant;
begin sel := 'Lb.sel'; end;
function Tr.sel(args: TPyList): Variant;
begin sel := args.count; end;
end.
