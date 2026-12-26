{ Found by a batch of everyday programs. }
{$mode delphi}{$H+}
uses SysUtils, Generics.Collections;
type
  TLRU<K, V> = class
  type TNode = class Key: K; Value: V; Prev, Next: TNode; end;
  private FMap: TDictionary<K, TNode>; FHead, FTail: TNode; FCap: Integer; FOnEvict: procedure(const AKey: K; const AVal: V) of object;
    procedure Unlink(N: TNode); procedure PushFront(N: TNode);
  public
    constructor Create(ACap: Integer); destructor Destroy; override;
    function Get(const AKey: K; out AVal: V): Boolean; procedure Put(const AKey: K; const AVal: V);
    function Keys: TArray<K>;
  end;
constructor TLRU<K, V>.Create(ACap: Integer);
begin inherited Create; FCap := ACap; FMap := TDictionary<K, TNode>.Create; FHead := TNode.Create; FTail := TNode.Create; FHead.Next := FTail; FTail.Prev := FHead; end;
destructor TLRU<K, V>.Destroy;
var N, M: TNode;
begin N := FHead; while N <> nil do begin M := N.Next; N.Free; N := M; end; FMap.Free; inherited; end;
procedure TLRU<K, V>.Unlink(N: TNode); begin N.Prev.Next := N.Next; N.Next.Prev := N.Prev; end;
procedure TLRU<K, V>.PushFront(N: TNode); begin N.Next := FHead.Next; N.Prev := FHead; FHead.Next.Prev := N; FHead.Next := N; end;
function TLRU<K, V>.Get(const AKey: K; out AVal: V): Boolean;
var N: TNode;
begin Result := FMap.TryGetValue(AKey, N); if Result then begin Unlink(N); PushFront(N); AVal := N.Value; end else AVal := Default(V); end;
procedure TLRU<K, V>.Put(const AKey: K; const AVal: V);
var N: TNode;
begin
  if FMap.TryGetValue(AKey, N) then begin N.Value := AVal; Unlink(N); PushFront(N); Exit; end;
  if FMap.Count >= FCap then begin N := FTail.Prev; Unlink(N); FMap.Remove(N.Key); N.Free; end;
  N := TNode.Create; N.Key := AKey; N.Value := AVal; FMap.Add(AKey, N); PushFront(N);
end;
function TLRU<K, V>.Keys: TArray<K>;
var N: TNode; I: Integer;
begin SetLength(Result, FMap.Count); N := FHead.Next; I := 0; while N <> FTail do begin Result[I] := N.Key; Inc(I); N := N.Next; end; end;
var C: TLRU<string, Integer>; V: Integer; S: string; D: TLRU<Integer, string>; W: string; I: Integer;
begin
  C := TLRU<string, Integer>.Create(3);
  C.Put('a', 1); C.Put('b', 2); C.Put('c', 3); WriteLn(C.Get('a', V), V); C.Put('d', 4); WriteLn(C.Get('b', V), V);
  for S in C.Keys do Write(S, ' '); WriteLn; C.Put('c', 33); WriteLn(string.Join(',', C.Keys)); C.Free;
  D := TLRU<Integer, string>.Create(2); for I := 1 to 5 do D.Put(I, IntToStr(I * I)); WriteLn(D.Get(5, W), W, D.Get(3, W), '[', W, ']', Length(D.Keys)); D.Free;
end.
