{ An alias of a list over a nested type beside the plain list, two instances. }
{$mode delphi}{$H+}
uses Generics.Collections;
type TBus<T> = class public type TEv = procedure(const a: T) of object; TSub = record Ev: TEv; Tag: Integer; end; TSubs = TList<TSub>; private FSubs: TSubs; FAlt: TList<TSub>; public constructor Create; destructor Destroy; override; procedure On_(e: TEv; tag: Integer); procedure Fire(const a: T); end;
 TLog = class procedure S(const a: string); procedure I(const a: Integer); end;
constructor TBus<T>.Create; begin FSubs := TSubs.Create; FAlt := TList<TSub>.Create; end; destructor TBus<T>.Destroy; begin FSubs.Free; FAlt.Free; inherited; end;
procedure TBus<T>.On_(e: TEv; tag: Integer); var s: TSub; begin s.Ev := e; s.Tag := tag; FSubs.Add(s); FAlt.Insert(0, s); end; procedure TBus<T>.Fire(const a: T); var s: TSub; begin for s in FSubs do begin Write(s.Tag, ':'); s.Ev(a); end; WriteLn(FAlt[0].Tag); end;
procedure TLog.S(const a: string); begin WriteLn('s ', a); end; procedure TLog.I(const a: Integer); begin WriteLn('i ', a); end;
var b: TBus<string>; c: TBus<Integer>; l: TLog;
begin l := TLog.Create; b := TBus<string>.Create; c := TBus<Integer>.Create; b.On_(l.S, 1); b.On_(l.S, 2); c.On_(l.I, 3); b.Fire('x'); c.Fire(7); b.Free; c.Free; l.Free; end.
