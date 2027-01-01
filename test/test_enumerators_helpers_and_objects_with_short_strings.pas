program test_enumerators_helpers_and_objects_with_short_strings; {$mode objfpc}{$H+}{$modeswitch advancedrecords}{$modeswitch typehelpers}
uses sysutils, classes;
var kase: Integer;
type S6 = string[6]; TRec = record a: S6; b: Integer; end; PRec = ^TRec;
 TEnum = class i: Integer; l: TList; function GetCurrent: S6; function MoveNext: Boolean; property Current: S6 read GetCurrent; end; TCol = class l: TList; constructor Create; function GetEnumerator: TEnum; end;
 TH = type helper for S6 function up: S6; function len: Integer; end; TIH = type helper for Integer function s: S6; procedure inc2; end;
 TObj = object a: S6; n: Integer; procedure init(const s: S6); function g: S6; end; TObj2 = object a: S6; n: Integer; b: S6; procedure init(const s: S6); function g: S6; end;
 TFw = class; TFwC = class of TFw; TFw = class nm: S6; nx: TFw; class function mk(const s: S6): TFw; function add(const s: S6): TFw; function txt: string; destructor Destroy; override; end;
 IV = interface procedure v(x: TFw); end; TVis = class(TInterfacedObject, IV) s: string; procedure v(x: TFw); end;
constructor TCol.Create; var i: Integer; p: PRec; begin l := TList.Create; for i := 1 to 3 do begin new(p); p^.a := 'r' + inttostr(i); p^.b := i; l.add(p); end; end; function TCol.GetEnumerator: TEnum; begin result := TEnum.Create; result.i := -1; result.l := l; end;
function TEnum.GetCurrent: S6; begin result := PRec(l[i])^.a; end; function TEnum.MoveNext: Boolean; begin inc(i); result := i < l.count; end;
function TH.up: S6; begin result := uppercase(self); end; function TH.len: Integer; begin result := length(self); end; function TIH.s: S6; begin str(self, result); end; procedure TIH.inc2; begin self := self + 2; end;
procedure TObj.init(const s: S6); begin a := s; n := length(s); end; function TObj.g: S6; begin result := a + 'g'; end; procedure TObj2.init(const s: S6); begin a := s; n := length(s); end; function TObj2.g: S6; begin result := a + b; end;
class function TFw.mk(const s: S6): TFw; begin result := TFwC(self).Create; result.nm := s; end; function TFw.add(const s: S6): TFw; begin nx := mk(s); result := nx; end; function TFw.txt: string; begin result := nm; if nx <> nil then result := result + '>' + nx.txt; end; destructor TFw.Destroy; begin write('~', nm); nx.free; inherited; end; procedure TVis.v(x: TFw); begin s := s + x.nm; end;
procedure c0; var c: TCol; s: S6; t: string; begin c := TCol.Create; t := ''; for s in c do t := t + s + ','; write(t, PRec(c.l[1])^.a + 'z', PRec(c.l[2])^.b); end;
procedure c1; var s: S6; i: Integer; begin s := 'abc'; write(s.up + 'x', s.len, s.up.len); i := 40; i.inc2; write(i.s + 'y', i.s.len); end;
procedure c2; var o: TObj; p: TObj2; q: array[0..1] of TObj2; begin o.init('obj'); p.init('sub'); p.b := 'B'; q[1] := p; q[1].a := 'qq'; write(o.g + '!', p.g, q[1].g, q[1].n, p.a); with q[1] do write(g, a, b); end;
procedure c3; var f: TFw; v: IV; w: TVis; begin f := TFw.mk('one'); f.add('two').add('three'); write(f.txt); w := TVis.Create; v := w; v.v(f); v.v(f.nx); write(w.s); f.free; end;
procedure c4; var a: array of TRec; i: Integer; r: TRec; begin setlength(a, 4); for i := 0 to 3 do begin a[i].a := chr(97 + i) + 'x'; a[i].b := i * i; end; r := a[3]; a[3] := a[0]; a[0] := r; a := copy(a, 0, 3); insert(r, a, 1); delete(a, 2, 1); for r in a do write(r.a, r.b, ' '); write(length(a)); insert(r, a, length(a)); write(length(a), a[high(a)].a); end;
procedure c5; var s, t: S6; u: string; i: Integer; begin s := 'abcdef'; s := s + 'g'; write(s, length(s)); insert('ZZ', s, 2); write(s); delete(s, 1, 3); write(s); t := copy(s, 2, 10); write(t, pos('c', s)); write(s); u := s; u := u + s + t; write(u); s := ''; for i := 1 to 9 do s := s + chr(48 + i); write(s); setlength(s, 3); write(s + s); write(s = '123', s < '1234', comparestr(s, t) < 0, sizeof(s)); fillchar(s, sizeof(s), 3); write(length(s)); end;
procedure c6; var m: array[1..3] of S6 = ('x', 'yy', 'zzz'); p: ^S6; q: PShortString; c: PChar; begin p := @m[2]; write(p^ + 'p'); p^ := 'new'; inc(p); write(p^, m[2]); q := @m[1]; write(q^, length(q^)); c := @m[3][1]; write(c[0], c[2], ord(m[3][0])); m[1] := m[3]; m[3][2] := '-'; write(m[1], m[3]); end;
procedure main;
begin case kase of 0: c0; 1: c1; 2: c2; 3: c3; 4: c4; 5: c5; 6: c6; end; writeln; end;
begin for kase := 0 to 6 do main; end.
