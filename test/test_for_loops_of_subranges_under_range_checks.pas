{ Every kind of for loop up to the last value. }
{$R+}
type T = 0..7; TE = (ea, eb, ec); TC = 'a'..'e';
var s: T; e: TE; ar: array[1..3] of T = (7, 0, 7); c: TC; b: Byte; bs: set of T = [1, 7]; es: set of TE = [eb, ec]; sm: ShortInt;
begin
 for s := 0 to 7 do write(s); writeln; for s := 7 downto 0 do write(s); writeln; for s in bs do write(s); writeln; for s in ar do write(s); writeln;
 for e in es do write(ord(e)); writeln; for c in ['a'..'e'] do write(c); writeln; for b := 250 to 255 do write(b); writeln; for b := 3 downto 0 do write(b); writeln;
 for e in TE do write(ord(e)); for s in T do write(s); writeln; for e := ec downto ea do write(ord(e)); for c := 'a' to 'e' do write(c); for sm := 126 to 127 do write(sm); for s in [0, 7] do write(s); writeln;
end.
