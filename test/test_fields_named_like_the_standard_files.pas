{ @Output[i], WriteLn(ErrOutput) are the fields. }
{$mode delphi}
type TC = class Output: array of Byte; Input: array[0..2] of Integer; ErrOutput: Integer; Rec: Integer; procedure P; end; procedure Bump(p: PInteger); begin Inc(p^); end;
var Rec: array[0..1] of string; X: Integer;
type TD = class X: Integer; procedure Q; end;
procedure TD.Q; var p: PInteger; begin p := @X; p^ := 5; WriteLn(X, Self.X); Inc(X); Dec(X, 3); WriteLn(X); end;
procedure TC.P; var p: PByte; q: PInteger; i: Integer; begin SetLength(Output, 3); Output[1] := 7; p := @Output[1]; WriteLn(p^); q := @Input[2]; q^ := 9; WriteLn(Input[2]); q := @ErrOutput; q^ := 3; Bump(@ErrOutput); WriteLn(ErrOutput); q := @Rec; q^ := 4; WriteLn(Rec, SizeOf(Rec), Length(Output), High(Input)); Inc(Input[1]); Inc(ErrOutput, 2); WriteLn(Input[1], ErrOutput); WriteLn(Output[1]); FillChar(Output[0], 2, 1); Move(Output[0], Input[0], 2); WriteLn(Input[0]); WriteLn; end;
var c: TC; d: TD; begin c := TC.Create; c.P; d := TD.Create; d.Q; WriteLn(X); end.
