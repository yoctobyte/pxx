{ both declared }
{$mode objfpc}{$H+}
type TR = record v: Double; end;
operator := (const d: Double) z: TR; begin z.v := d; end;
operator := (const r: TR) z: Double; begin z := r.v; end;
operator := (const c: Currency) z: TR; begin z.v := c; end;
operator := (const r: TR) z: Currency; begin z := r.v; end;
var r: TR; c: Currency; d: Double; begin c := 2.5; r := c; WriteLn(r.v:0:2); d := 1.25; r := d; WriteLn(r.v:0:2); c := r; d := r; WriteLn(c:0:2, ' ', d:0:2); end.
