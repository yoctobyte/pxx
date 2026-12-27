{ without a value: as text }
{$mode objfpc}
{$IF Foo=Bar} {$DEFINE A1} {$ENDIF} {$IF Foo=Foo} {$DEFINE A2} {$ENDIF} {$IF Foo<>Bar} {$DEFINE A3} {$ENDIF} {$IF foo=FOO} {$DEFINE A4} {$ENDIF}
type T1 = LongInt; T2 = LongInt; TC = class end; {$IF T1=T2} {$DEFINE A5} {$ENDIF} {$IF T1=LongInt} {$DEFINE A6} {$ENDIF} {$IF TC=T1} {$DEFINE A7} {$ENDIF} {$IF TC=Foo} {$DEFINE A8} {$ENDIF} {$IF T1=T1} {$DEFINE A9} {$ENDIF}
begin {$ifdef A1} Write('1 '); {$endif} {$ifdef A2} Write('2 '); {$endif} {$ifdef A3} Write('3 '); {$endif} {$ifdef A4} Write('4 '); {$endif} {$ifdef A5} Write('5 '); {$endif} {$ifdef A6} Write('6 '); {$endif} {$ifdef A7} Write('7 '); {$endif} {$ifdef A8} Write('8 '); {$endif} {$ifdef A9} Write('9 '); {$endif} WriteLn; end.
