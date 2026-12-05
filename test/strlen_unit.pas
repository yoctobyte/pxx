{ A unit that calls StrLen with no `uses`, as FPC widestr.pas:377 does.
  Used by strlen_is_a_system_routine.pas. }
unit strlen_unit;
interface
function UnitLen(p: PAnsiChar): SizeInt;
implementation
function UnitLen(p: PAnsiChar): SizeInt;
begin
  UnitLen := StrLen(p);
end;
end.
