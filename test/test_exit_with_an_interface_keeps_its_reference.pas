{ Exit(P) with an interface out of a list, a parameter, a loop. }
{$mode objfpc}{$H+}
uses SysUtils;
type IP = interface ['{11111111-2222-3333-4444-555555555555}'] function N: string; end;
 TP = class(TInterfacedObject, IP) S: string; constructor Create(const x: string); function N: string; destructor Destroy; override; end;
 TL = class FL: array of IP; procedure Add(const P: IP); function Find(const x: string): IP; function Find2(const x: string): IP; end;
constructor TP.Create(const x: string); begin S := x; end; function TP.N: string; begin Result := S; end; destructor TP.Destroy; begin WriteLn('~', S); inherited; end;
procedure TL.Add(const P: IP); begin SetLength(FL, Length(FL) + 1); FL[High(FL)] := P; end;
function TL.Find(const x: string): IP; var P: IP; begin for P in FL do if P.N = x then Exit(P); Result := nil; end;
function TL.Find2(const x: string): IP; var i: Integer; begin for i := 0 to High(FL) do if FL[i].N = x then Exit(FL[i]); Result := nil; end;
var l: TL; c: IP;
begin l := TL.Create; l.Add(TP.Create('r')); l.Add(TP.Create('u'));
{1}WriteLn(l.Find('u') = nil);
{2}WriteLn(l.Find('z') = nil);
{3}WriteLn(l.Find2('u') = nil);
{4}c := l.Find('r'); c := nil;
{5}WriteLn(Supports(l.Find('u'), IP));
{6}if Supports(l.Find('u'), IP, c) then c := nil;
WriteLn('free'); l.Free; WriteLn('end');
end.
