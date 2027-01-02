program test_a_field_named_like_an_inherited_default_property;
{$mode delphi}
type
  TP = class
  private FItems: array[0..3] of Integer; function GI(i: Integer): Integer; procedure SI(i, v: Integer); function GN(const n: string): Integer;
  public Count: Integer; property Items[i: Integer]: Integer read GI write SI; default; property Named[const n: string]: Integer read GN;
    procedure Fill; function Sum: Integer; class var Inst: TP; end;
  TQ = class(TP) Items: string; procedure T(Count: Integer); end;
var Items: Integer = 40; i: Integer;
function TP.GI(i: Integer): Integer; begin Result := FItems[i]; end;
procedure TP.SI(i, v: Integer); begin FItems[i] := v; Inc(Count); end;
function TP.GN(const n: string): Integer; begin Result := Length(n) * 100 + Count; end;
procedure TP.Fill; var i: Integer; procedure One(i: Integer); begin Items[i] := Items[i] + i; Self[i] := Self[i] * 2; end;
begin for i := 0 to 3 do begin Items[i] := i + 1; One(i); end; Inst := Self; end;
function TP.Sum: Integer; var v: Integer; begin Result := 0; for v in FItems do Result := Result + v; with Inst do Result := Result + Items[1] + Named['ab']; end;
procedure TQ.T(Count: Integer); begin Items := 'it'; Self.Count := Count + 1;  writeln(Items, ' ', TP(Self).Items[2], ' ', Self[2], ' ', Count, ' ', Self.Count, ' ', Named['a']); end;
type TMyArr = array of Integer; PNode = ^TNode; TNode = record next: PNode; i: Integer; end;
function Mk(n: Integer): TMyArr; var i: Integer; begin SetLength(Result, n); for i := 0 to High(Result) do Result[i] := i * i; end;
var q: TQ; n: PNode; nn: TNode; s: string; c: Char;
begin
  q := TQ.Create; q.Fill; writeln(q.Sum, ' ', q.Count, ' ', q[3], ' ', Items); q.T(7); writeln(q.Count, q.Items);
  nn.i := 3; nn.next := @nn; n := @nn; with n^.next^ do begin i := 4; next := nil; end; writeln(nn.i, ' ', nn.next = nil, ' ', i);
  i := 9; for i in Mk(4) do write(i, ' '); writeln; s := 'hey'; for c in s do begin s := 'zz'; write(c); end; writeln(s);
  for i := Length(s) downto 1 do begin s := s + 'k'; write(i); end; writeln(s);
  case i of 0..3: writeln('low'); else writeln('hi'); end; q.Free;
end.
