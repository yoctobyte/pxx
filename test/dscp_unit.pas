{ A unit that names DefaultSystemCodePage with NO `uses sysutils`, as FPC
  widestr.pas:358 does. Used by defaultsystemcodepage_is_one_variable.pas. }
unit dscp_unit;
interface
procedure SetIt(cp: Word);
function ReadIt: Word;
implementation
procedure SetIt(cp: Word);
begin
  DefaultSystemCodePage := cp;
end;
function ReadIt: Word;
begin
  ReadIt := DefaultSystemCodePage;
end;
end.
