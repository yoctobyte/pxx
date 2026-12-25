unit pykwunit;
{ a Pascal routine's last parameter `pykw`, a TPyDict, takes the keywords no
  other parameter does }
interface
uses pylib;
function labelled(const a: Variant; const b: Variant = nil; const pykw: TPyDict = nil): AnsiString;
{$PYSTAR}
function gathered(const a: Variant; rest: TPyList; const pykw: TPyDict = nil): AnsiString;
type
  Box = class
    seen: AnsiString;
    constructor Create(const w: Variant; const pykw: TPyDict = nil);
    function put(const x: Variant; const pykw: TPyDict = nil): AnsiString;
  end;
implementation
function PyDictV(d: TPyDict): Variant;
begin
  PyDictV := d;
end;
function kws(d: TPyDict): AnsiString;
begin
  if d = nil then kws := '-' else kws := pystr_of(PyDictV(d));
end;
function labelled(const a: Variant; const b: Variant; const pykw: TPyDict): AnsiString;
begin
  labelled := pystr_of(a) + ' ' + pystr_of(b) + ' ' + kws(pykw);
end;
function gathered(const a: Variant; rest: TPyList; const pykw: TPyDict): AnsiString;
begin
  gathered := pystr_of(a) + ' ' + pystr_of(rest.count) + ' ' + kws(pykw);
end;
constructor Box.Create(const w: Variant; const pykw: TPyDict);
begin
  seen := pystr_of(w) + ' ' + kws(pykw);
end;
function Box.put(const x: Variant; const pykw: TPyDict): AnsiString;
begin
  put := pystr_of(x) + ' ' + kws(pykw);
end;
end.
