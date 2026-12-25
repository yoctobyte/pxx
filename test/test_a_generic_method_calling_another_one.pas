{ Rev2<T> calls Rev<T>; Pr<T> calls itself. }
{$mode delphi}
uses Generics.Collections, Generics.Defaults;
type TU = class class function Rev<T>(const a: TArray<T>): TArray<T>; static; class function Rev2<T>(const a: TArray<T>): TArray<T>; static; class procedure Pr<T>(const a: TArray<T>; n: Integer); static; end;
class function TU.Rev2<T>(const a: TArray<T>): TArray<T>; begin Result := Rev<T>(Rev<T>(a)); end;
class function TU.Rev<T>(const a: TArray<T>): TArray<T>; var i: Integer; begin SetLength(Result, Length(a)); for i := 0 to High(a) do Result[High(a) - i] := a[i]; end;
class procedure TU.Pr<T>(const a: TArray<T>; n: Integer); begin if n > 0 then TU.Pr<T>(TU.Rev<T>(a), n - 1) else WriteLn(Length(a)); end;
var a: TArray<Integer>; s: TArray<string>; i: Integer; x: string; begin a := TArray<Integer>.Create(1, 2, 3); for i in TU.Rev<Integer>(a) do Write(i); for i in TU.Rev2<Integer>(a) do Write(i); s := TArray<string>.Create('a', 'b'); for x in TU.Rev2<string>(s) do Write(x); TU.Pr<Integer>(a, 2); end.
