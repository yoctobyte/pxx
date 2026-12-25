{ RolByte .. PopCnt, IndexChar, GetMemory, ExitProc with no uses clause. }
{$mode objfpc}{$H+}
var old: CodePointer; x: Integer = 65; b: Byte; w: Word; q: QWord; p: Pointer; a: array[0..3] of Char = 'ab'#0'c';
procedure E1; begin WriteLn('E1 ', ExitCode); ExitProc := old; ExitCode := 0; end;
procedure E2; begin WriteLn('E2'); ExitProc := @E1; Halt(3); end;
begin b := $81; w := $8001; q := High(QWord); WriteLn(RolByte(b), ' ', RorByte(b, 3), ' ', RolWord(w, 5), ' ', RorWord(w), ' ', RolDWord(LongWord($80000001)), ' ', RorQWord(QWord(1)), ' ', PopCnt(q), PopCnt(b), PopCnt(w), PopCnt(LongWord(7)));
 WriteLn(IndexChar(a, 4, #0), IndexChar(a, 4, 'z'), DirectorySeparator, PathSeparator, StdOutputHandle, UnusedHandle, Space(3), '|', StrPas(@a)); p := GetMemory(9); WriteLn(p <> nil); FreeMemory(p); WriteLn(ExitProc = nil);
 old := ExitProc; ExitProc := @E2; Halt(5); end.
