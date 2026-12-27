{$mode objfpc}{$H+}
unit destroywithoutdestructor;
interface
type TV = class S: string; end; TW = class(TV) destructor Destroy; override; end; TH = class A: array[0..1] of TV; V: TV; function G: TV; procedure Go; end;
procedure Run;
implementation
destructor TW.Destroy; begin WriteLn('w'); inherited; end;
function TH.G: TV; begin Result := V; end;
procedure TH.Go; begin A[0] := TV.Create; A[1] := TW.Create; V := TW.Create; A[0].Destroy; A[1].Destroy; G.Destroy; end;
procedure Run; var v: TV; h: TH; begin v := TV.Create; v.S := 'a'; v.Destroy; v := TW.Create; v.S := 'bb'; v.Destroy; h := TH.Create; h.Go; h.V := TV.Create; h.V.Destroy; if True then h.Destroy else v.Destroy; WriteLn('ok'); end;
end.
