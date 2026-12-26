{ class operator TV<T>.Add, and generic operators that use each other. }
program opg;
{$mode delphi}
type
  TV<T> = record
    X: T;
    class operator Subtract(const a, b: TV<T>): TV<T>;
    class operator Add(const a, b: TV<T>): TV<T>;
    class operator Negative(const a: TV<T>): TV<T>;
    class operator NotEqual(const a, b: TV<T>): Boolean;
    class operator Equal(const a, b: TV<T>): Boolean;
  end;
class operator TV<T>.Subtract(const a, b: TV<T>): TV<T>;
begin
  Result := a + (-b);
end;
class operator TV<T>.NotEqual(const a, b: TV<T>): Boolean;
begin
  Result := not (a = b);
end;
class operator TV<T>.Add(const a, b: TV<T>): TV<T>;
begin
  Result.X := a.X + b.X;
end;
class operator TV<T>.Negative(const a: TV<T>): TV<T>;
begin
  Result.X := -a.X;
end;
class operator TV<T>.Equal(const a, b: TV<T>): Boolean;
begin
  Result := a.X = b.X;
end;
var a, b: TV<Integer>; c, d: TV<Double>;
begin
  a.X := 7; b.X := 9; WriteLn((a - b).X, a <> b, a <> a);
  c.X := 1.5; d.X := 0.25; WriteLn((c - d).X:0:2, c <> d);
end.
