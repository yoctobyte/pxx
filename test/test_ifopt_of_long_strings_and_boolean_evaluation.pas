{ ifopt H and B }
{$mode objfpc}{$H+}{$B+}
begin
  {$ifopt H+}Write(1);{$endif}{$ifopt B+}Write(2);{$endif}{$ifopt H-}Write(3);{$endif}
  {$B-}{$ifopt B-}Write(4);{$endif}{$H-}{$ifopt H-}Write(5);{$endif}{$ifopt H+}Write(6);{$endif}
  WriteLn;
end.
