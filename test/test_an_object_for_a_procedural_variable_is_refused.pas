{ an object is no routine }
{$mode delphi}
type TF = function(a: Integer): Integer;
var f: TF; o: TObject;
begin o := TObject.Create; f := o; WriteLn(f(1)); end.
