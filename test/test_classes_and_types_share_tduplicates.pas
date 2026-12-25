{ TDuplicates is one type in Classes and Types. }
{$mode objfpc}{$H+}
uses Classes, Types;
var a: Classes.TDuplicates; b: Types.TDuplicates; l: TStringList; p: TPoint; r: TRect;
begin b := dupError; a := b; l := TStringList.Create; l.Duplicates := b; l.Sorted := True; l.Add('x'); try l.Add('x'); except WriteLn('dup'); end; WriteLn(Ord(Classes.dupAccept), Ord(a), dupError = Types.dupError); p := Point(1, 2); r := Rect(1, 2, 3, 4); WriteLn(p.x, r.Bottom); end.
