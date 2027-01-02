program test_writing_past_a_member_private_to_another_unit;
{$mode delphi}
uses names_hidden_members_unit, names_scope_private_unit;
type
  TUD = class(TUB) procedure W; procedure N; end;
  TX = class(TAnc) Hid: string; procedure X; end;
procedure TUD.W;
  procedure Inner; begin F := F * 2; writeln('in ', F, ' ', M, ' ', P); with Self do F := F + 1; end;
var p2: ^Integer; i: Integer;
begin F := 10; Inc(F); Inner; p2 := @F; p2^ := p2^ + 100; writeln(F); for i := F to F + 1 do write(i, ' '); writeln; Self.F := F div 2; writeln(Self.F, ' ', TUA(Self).F); end;
procedure TUD.N; begin with TUD.Create do begin F := 3; writeln(F, ' ', Self.F); Free; end; end;
procedure TX.X; begin Hid := 'own'; Prot := Prot + 5; Pub := 6; writeln(Hid, Prot, Pub); end;
var d: TUD; x: TX; r: TUB;
begin
  d := TUD.Create; d.SetAll; d.W; d.N; writeln(d.Show, ' ', d.F); d.F := d.F + 1; Inc(d.F, 2); writeln(d.F, ' ', d.M + 1);
  r := d; r.F := 9; writeln(r.F, ' ', r.M, ' ', r.Show); x := TX.Create; x.X; writeln(x.Hid, x.Pub); d.Free; x.Free;
end.
