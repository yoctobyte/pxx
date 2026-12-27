{ no control codes when the output is no terminal }
uses crt;
begin
  TextColor(LightRed); Write('a'); TextBackground(Blue); Write('b', TextAttr); GotoXY(5, 3); Write('c'); ClrEol;
  NormVideo; WriteLn('d', TextAttr); HighVideo; Write('e', TextAttr); LowVideo; TextColor(Green + Blink);
  WriteLn(TextAttr); Delay(1); WriteLn(Lo(WindMax), ' ', Hi(WindMax), ' ', WindMaxX, ' ', LastMode, ' ', C80, Font8x8);
end.
