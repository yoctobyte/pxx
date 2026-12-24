{$mode delphi} uses unit_generic_elsewhere; type TR = record a, b, c: Integer; end;  var i: Integer; procedure P; begin TS<TR>.Create; end; begin P; end.
