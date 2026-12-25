{ A property picks the accessor of its own type; with-scoped writes call the setter. }
{$mode objfpc}{$H+}
type TP = record x, y: Integer; end;
  TC = class private FS: string; FN: Integer; FP: TP; procedure SetIt(a, b: Integer); overload; procedure SetIt(const p: TP); overload; procedure SetIt(const s: string); overload; procedure SetIt(n: Integer); overload; function Get(i: Integer): string; overload; function Get: string; overload; procedure Put(const s: string); overload; procedure Put(i: Integer; const s: string); overload;
   public property S: string read FS write SetIt; property N: Integer read FN write SetIt; property P: TP read FP write SetIt; property G: string read Get write Put; property A[i: Integer]: string read Get write Put; default; procedure T; end;
procedure TC.SetIt(a, b: Integer); begin WriteLn('ab'); end; procedure TC.SetIt(const p: TP); begin FP := p; Write('p '); end; procedure TC.SetIt(const s: string); begin FS := s; Write('s '); end; procedure TC.SetIt(n: Integer); begin FN := n; Write('n '); end;
function TC.Get(i: Integer): string; begin Result := 'g' + Chr(48 + i); end; function TC.Get: string; begin Result := 'plain'; end; procedure TC.Put(const s: string); begin Write('put', s, ' '); end; procedure TC.Put(i: Integer; const s: string); begin Write('put', i, s, ' '); end;
procedure TC.T; var q: TP; begin q.x := 5; S := 'a'; N := 2; P := q; G := 'z'; A[3] := 'y'; Self[4] := 'x'; Self.G := 'w'; WriteLn(S, N, P.x, G, A[2], Self[1], Self.G); end;
var c: TC; q: TP;
begin c := TC.Create; q.x := 7; c.S := 'q'; c.N := 4; c.P := q; c.G := 'u'; c.A[1] := 'v'; c[2] := 'w'; WriteLn(c.S, c.N, c.P.x, c.G, c.A[1], c[3]); c.T; with c do begin S := 'k'; G := 'l'; A[5] := 'm'; WriteLn(S, G, A[6]); end; c.Free; end.
