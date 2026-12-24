{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxattr;
{$MODE PXX}
{ Attributes by a computed name, for library modules. `getattr(o, name)` in a
  module puts every method of the program that imports it on the boxed calling
  convention, so that any of them can be handed out; these read the same
  attributes through the object's run-time tables and cost the program nothing. }

interface

uses pylib;

function attr(const o: Variant; const name: AnsiString): Variant;
function attr_or(const o: Variant; const name: AnsiString; const dflt: Variant): Variant;
function has_attr(const o: Variant; const name: AnsiString): Boolean;

implementation

function attr(const o: Variant; const name: AnsiString): Variant;
var r: Variant;
begin
  r := pydynattr_get_v(o, name);
  Result := r;
end;

function has_attr(const o: Variant; const name: AnsiString): Boolean;
begin
  Result := pydynattr_has_any_v(o, name);
end;

function attr_or(const o: Variant; const name: AnsiString; const dflt: Variant): Variant;
var r: Variant;
begin
  if pydynattr_has_any_v(o, name) then r := pydynattr_get_v(o, name) else r := dflt;
  Result := r;
end;

end.
