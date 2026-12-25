{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxattr;
{$MODE PXX}
{ Attributes by a computed name, for library modules. `getattr(o, name)` in a
  module puts every method of the program that imports it on the boxed calling
  convention, so that any of them can be handed out; these read the same
  attributes through the object's run-time tables and cost the program nothing.
  A computed `setattr` makes every field of its module a variant; set_attr is
  the store without that. }

interface

uses pylib;

function attr(const o: Variant; const name: AnsiString): Variant;
function attr_or(const o: Variant; const name: AnsiString; const dflt: Variant): Variant;
function has_attr(const o: Variant; const name: AnsiString): Boolean;
procedure set_attr(const o: Variant; const name: AnsiString; const v: Variant);
procedure del_attr(const o: Variant; const name: AnsiString);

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

procedure set_attr(const o: Variant; const name: AnsiString; const v: Variant);
begin
  pyuser_setattr_v(o, name, v);
end;

procedure del_attr(const o: Variant; const name: AnsiString);
begin
  pydynattr_del_v(o, name);
end;

end.
