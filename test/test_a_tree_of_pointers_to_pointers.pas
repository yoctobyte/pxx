{ with a method callback }
{$mode objfpc}{$H+}
uses SysUtils;
type PNode = ^TNode; TNode = record key: string; left, right: PNode; link: ^PNode; end; PPNode = ^PNode;
  TVisit = procedure(n: PNode; depth: Integer; var stop: Boolean) of object;
  TTree = class private FRoot: PNode; FCount: Integer; function Slot(const k: string): PPNode; public destructor Destroy; override; procedure Add(const k: string); function Del(const k: string): Boolean; procedure Walk(v: TVisit); property Count: Integer read FCount; end;
  TPr = class S: string; Max: Integer; procedure V(n: PNode; depth: Integer; var stop: Boolean); end;
function TTree.Slot(const k: string): PPNode;
begin Result := @FRoot; while (Result^ <> nil) and (Result^^.key <> k) do if k < Result^^.key then Result := @Result^^.left else Result := @Result^^.right; end;
procedure TTree.Add(const k: string); var s: PPNode; begin s := Slot(k); if s^ = nil then begin New(s^); s^^.key := k; s^^.left := nil; s^^.right := nil; s^^.link := s; Inc(FCount); end; end;
function TTree.Del(const k: string): Boolean;
var s, m: PPNode; d: PNode;
begin s := Slot(k); Result := s^ <> nil; if not Result then Exit; d := s^;
  if d^.left = nil then s^ := d^.right else if d^.right = nil then s^ := d^.left
  else begin m := @d^.right; while m^^.left <> nil do m := @m^^.left; d^.key := m^^.key; s := m; d := m^; m^ := d^.right; end;
  Dispose(d); Dec(FCount); end;
procedure TTree.Walk(v: TVisit);
var stop: Boolean;
  procedure Go(n: PNode; d: Integer); begin if (n = nil) or stop then Exit; Go(n^.left, d + 1); if not stop then v(n, d, stop); Go(n^.right, d + 1); end;
begin stop := False; Go(FRoot, 0); end;
destructor TTree.Destroy;
  procedure Free1(var n: PNode); begin if n = nil then Exit; Free1(n^.left); Free1(n^.right); Dispose(n); n := nil; end;
begin Free1(FRoot); WriteLn(FRoot = nil); inherited Destroy; end;
procedure TPr.V(n: PNode; depth: Integer; var stop: Boolean); begin S := S + n^.key + IntToStr(depth) + ' '; if n^.link^ <> n then S := S + '? '; stop := Length(S) > Max; end;
var t: TTree; p: TPr; w: string;
begin t := TTree.Create; p := TPr.Create; p.Max := 100; for w in ['m', 'c', 'x', 'a', 'd', 'z', 'n', 'm'] do t.Add(w); t.Walk(@p.V); WriteLn(p.S, t.Count);
 WriteLn(t.Del('z'), t.Del('q'), t.Count); p.S := ''; p.Max := 6; t.Walk(@p.V); WriteLn(p.S); t.Free; p.Free; end.
