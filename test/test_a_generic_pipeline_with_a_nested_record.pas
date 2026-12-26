{ A nested record behind a nested function type. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Generics.Collections;
type
  TMsgKind = (mkText, mkQuit); TMsg = record Kind: TMsgKind; case Integer of 0: (A, B: SmallInt); 1: (L: LongInt); 2: (P: Pointer); end;
  TStage<TIn, TOut> = class private type TFn = function(const a: TIn): TOut; TNode = record Name: string; Fn: TFn; end; private FList: TList<TNode>; function GetItem(i: Integer): TNode; public constructor Create; destructor Destroy; override; function Add(const n: string; f: TFn): TStage<TIn, TOut>; function Run(const a: TIn): TArray<TOut>; property Items[i: Integer]: TNode read GetItem; default; end;
constructor TStage<TIn, TOut>.Create; begin FList := TList<TNode>.Create; end; destructor TStage<TIn, TOut>.Destroy; begin FList.Free; inherited; end; function TStage<TIn, TOut>.GetItem(i: Integer): TNode; begin Result := FList[i]; end;
function TStage<TIn, TOut>.Add(const n: string; f: TFn): TStage<TIn, TOut>; var x: TNode; begin x.Name := n; x.Fn := f; FList.Add(x); Result := Self; end;
function TStage<TIn, TOut>.Run(const a: TIn): TArray<TOut>; var i: Integer; begin SetLength(Result, FList.Count); for i := 0 to High(Result) do Result[i] := FList[i].Fn(a); end;
function Len(const s: string): Integer; begin Result := Length(s); end; function Vow(const s: string): Integer; var c: Char; begin Result := 0; for c in LowerCase(s) do if CharInSet(c, ['a', 'e', 'i', 'o', 'u']) then Inc(Result); end; function Up(const i: Integer): string; begin Result := Format('<%.3d>', [i]); end;
var st: TStage<string, Integer>; s2: TStage<Integer, string>; r: TArray<Integer>; i: Integer; m: TMsg; q: TQueue<TMsg>; s: string; d: TObjectDictionary<string, TStringList>; k: string; ks: TArray<string>;
begin
  st := TStage<string, Integer>.Create; r := st.Add('len', Len).Add('vow', Vow).Run('Aeroplane'); for i := 0 to High(r) do Write(st[i].Name, '=', r[i], ' '); WriteLn; s2 := TStage<Integer, string>.Create; s2.Add('up', Up); for s in s2.Run(42) do WriteLn(s); st.Free; s2.Free;
  q := TQueue<TMsg>.Create; m.Kind := mkText; m.L := $00020001; q.Enqueue(m); m.Kind := mkQuit; m.A := -1; q.Enqueue(m); while q.Count > 0 do with q.Dequeue do WriteLn(Ord(Kind), ' ', A, ' ', B); q.Free;
  d := TObjectDictionary<string, TStringList>.Create([doOwnsValues]); for s in 'fruit:apple,veg:leek,fruit:pear,veg:kale,nut:pecan'.Split([',']) do begin k := Copy(s, 1, Pos(':', s) - 1); if not d.ContainsKey(k) then d.Add(k, TStringList.Create); d[k].Add(Copy(s, Pos(':', s) + 1, 99)); end; ks := d.Keys.ToArray; TArrayHelper<string>.Sort(ks); for k in ks do WriteLn(k, ' -> ', d[k].CommaText); d.Remove('veg'); WriteLn(d.Count, d.ContainsKey('veg')); d.Free;
end.
