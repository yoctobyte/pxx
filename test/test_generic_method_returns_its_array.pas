{$mode delphi}
uses SysUtils;
type TL<T> = class F: TArray<T>; function G: TArray<T>; procedure P(const v: TArray<T>); overload; procedure P(i: Integer; const v: array of T); overload; procedure Q; end;
function TL<T>.G: TArray<T>; begin SetLength(Result, 2); Result := F; end;
procedure TL<T>.P(const v: TArray<T>); begin F := v; end;
procedure TL<T>.P(i: Integer; const v: array of T); var a: TArray<T>; begin SetLength(a, Length(v)); for i := 0 to High(v) do a[i] := v[i]; F := a; end;
procedure TL<T>.Q; begin P(1, G); end;
var l: TL<Integer>;
begin l := TL<Integer>.Create; l.P(0, [4, 5, 6]); l.Q; WriteLn(l.F[2], Length(l.F)); end.
