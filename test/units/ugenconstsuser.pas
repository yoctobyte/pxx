{$mode objfpc}{$H+}
unit ugenconstsuser;
interface
procedure Go;
implementation
uses ugenconsts;
type TB = specialize TVec<string>;
const SMsg = 'wrong'; Num = 1;
procedure Go; var b: TB; begin b := TB.Create; b.Add('x'); WriteLn(b.Back); b.Free; end;
end.
