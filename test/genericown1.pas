unit genericown1;
{$mode objfpc}{$H+}
interface
type generic TG<T> = class
  F: array of T; procedure Add(const x: T); function Last: T; function Dump: string; function None: T; procedure Clr; function Sm: Integer; end;
var Cnt: Integer = 100;
implementation
procedure TG.Add(const x: T); begin SetLength(F, Length(F) + 1); F[High(F)] := x; Inc(Cnt); end;
function TG.Last: T; begin Result := F[High(F)]; end;
function TG.Dump: string; var i: Integer; begin Result := ''; for i := Low(F) to High(F) do begin Str(i, Result); Result := Result + ','; end; Result := UpCase(Copy(Result + 'zz', 1, 3)); end;
function TG.None: T; begin Result := Default(T); end;
procedure TG.Clr; var b: array[0..3] of Byte; begin FillChar(b, SizeOf(b), 7); Move(b[0], b[2], 2); if Assigned(F) and Odd(b[3]) then Cnt := Cnt + Abs(-b[2]) + Ord(Chr(1)) + Pred(3) + Trunc(1.5) + Lo(Word(258)); SetLength(F, 0); end;
function TG.Sm: Integer; begin Result := Cnt; end;
end.
