{ x: TA.TArr; s: TAmt. }
{$mode objfpc}{$H+} type TAmt = string; TA = class type TAmt = 0..99; TArr = array[0..2] of Integer; procedure M; end; procedure TA.M; begin end; var x: TA.TArr; s: TAmt; begin s := 'str'; WriteLn(s); end.
