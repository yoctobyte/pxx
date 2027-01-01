program test_class_named_as_a_nested_class_of_an_instance;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type
  generic TBox<T> = class
  public type
    TC = class
      v: T; n: Integer;
      constructor Create(a: T); destructor Destroy; override;
      procedure Push(const a: T); overload; procedure Push(const a: T; k: Integer); overload;
      function Top: T; virtual; class function Nm: string; property P: T read Top;
    end;
    TR = record x: T; function Get: T; procedure Put(const a: T); end;
  public c: TC; r: TR;
  end;
  TPlain = class
  public type TQ = class k: Integer; function Show: string; end;
  public q: TQ; constructor Create;
  end;
  TB = specialize TBox<Integer>;
  TC = class
    s: string;
    constructor Create(a: string); destructor Destroy; override;
    procedure Push(const a: string); overload; procedure Push(const a: string; k: Integer); overload;
    function Top: string; virtual; class function Nm: string; property P: string read Top;
  end;
  TC2 = class(TC) function Top: string; override; end;
  TR = record x: string; function Get: string; procedure Put(const a: string); end;
  TQ = class k: string; function Show: string; end;
constructor TBox.TC.Create(a: T); begin v := a; end;
destructor TBox.TC.Destroy; begin write('~n '); inherited; end;
procedure TBox.TC.Push(const a: T); begin v := a; Inc(n); end;
procedure TBox.TC.Push(const a: T; k: Integer); begin Push(a); Inc(n, k); end;
function TBox.TC.Top: T; begin Result := v; end;
class function TBox.TC.Nm: string; begin Result := 'nested'; end;
function TBox.TR.Get: T; begin Result := x; end;
procedure TBox.TR.Put(const a: T); begin x := a; end;
constructor TPlain.Create; begin q := TQ.Create; q.k := 8; end;
function TPlain.TQ.Show: string; begin Str(k, Result); end;
constructor TC.Create(a: string); begin s := a; end;
destructor TC.Destroy; begin write('~u '); inherited; end;
procedure TC.Push(const a: string); begin s := s + a; end;
procedure TC.Push(const a: string; k: Integer); begin while k > 0 do begin Push(a); Dec(k); end; end;
function TC.Top: string; begin Result := '<' + s + '>'; end;
class function TC.Nm: string; begin Result := 'unit'; end;
function TC2.Top: string; begin Result := '2' + inherited Top; end;
function TR.Get: string; begin Result := x + '!'; end;
procedure TR.Put(const a: string); begin x := a; end;
function TQ.Show: string; begin Result := k; end;
var b: TB; c: TC; r: TR; p: TPlain; q: TQ;
begin
  b := TB.Create; b.c := TB.TC.Create(3); b.c.Push(4); b.c.Push(5, 2); writeln(b.c.Top, b.c.n, b.c.P, b.c.Nm, TB.TC.Nm); b.r.Put(6); writeln(b.r.Get); b.c.Free; b.Free; writeln;
  c := TC2.Create('a'); c.Push('x'); c.Push('y', 2); writeln(c.Top, c.P, c.Nm, TC.Nm); c.Free; writeln; r.Put('rec'); writeln(r.Get);
  p := TPlain.Create; writeln(p.q.Show); p.q.Free; p.Free; q := TQ.Create; q.k := 'own'; writeln(q.Show); q.Free;
end.
