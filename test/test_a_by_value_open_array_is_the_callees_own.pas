program test_a_by_value_open_array_is_the_callees_own;
{$mode objfpc}{$H+}
{ `procedure P(a: array of T)` works on its own copy, whatever T is and wherever
  the argument comes from: a dynamic array, a fixed array, another open array
  parameter. The caller's strings must neither change nor be released. }
type tr=record a,b: LongInt; end; ts=set of Byte; s5=string[5]; tm=record s: AnsiString; n: LongInt; end; td=array of LongInt;
var r: array of tr; e: array of ts; f: array of s5; w: array of Char; fr: array[1..2] of tr; ff: array[1..2] of s5;
  s: array[0..1] of AnsiString; m: array[0..1] of tm; d: array of AnsiString; dm: array of tm; dd: array of td; i,j: LongInt; t: AnsiString; big: array[0..19999] of AnsiString;
procedure pr1(a: array of tr); begin a[0].a:=9; end;
procedure pe(a: array of ts); begin a[0]:=[7]; end;
procedure pf(a: array of s5); begin a[1]:='new'; end;
procedure pf2(a: array of s5); begin pf(a); t:=a[1]; end;
procedure pw(a: array of Char); begin a[0]:='n'; end;
procedure ps(a: array of AnsiString); var i: LongInt; begin for i:=0 to High(a) do begin a[i]:='new'; a[i]:=a[i]+'q'; end; t:=a[0]; end;
procedure pm(a: array of tm); var i: LongInt; begin for i:=0 to High(a) do begin a[i].s:='new'; a[i].s:=a[i].s+'r'; a[i].n:=9; end; t:=t+a[0].s; end;
procedure p2(a: array of AnsiString); begin ps(a); t:=t+a[0]; end;
procedure pr(a: array of AnsiString; n: LongInt); begin a[0]:=a[0]+'+'; if n>0 then pr(a,n-1) else t:=a[0]; end;
procedure pc(const a: array of AnsiString); var k: LongInt; begin t:=''; for k:=0 to High(a) do t:=t+a[k]; end;
begin
  SetLength(d,2); SetLength(dm,2);
  for i:=0 to 1 do begin s[i]:='s'; s[i]:=s[i]+chr(48+i); m[i].s:=s[i]+'m'; m[i].n:=i; d[i]:=s[i]+'d'; dm[i].s:=s[i]+'e'; end;
  for i:=0 to 19999 do big[i]:=chr(65+i mod 26)+'b';
  for j:=1 to 500 do begin ps(s); pm(m); ps(d); pm(dm); p2(d); p2(s); end; writeln(t);
  for j:=1 to 3 do ps(big);
  for i:=0 to 1 do writeln(s[i],' ',m[i].s,m[i].n,' ',d[i],' ',dm[i].s,dm[i].n);
  writeln(big[0],big[19999]); pr(d,3); writeln(t); pr(s,3); writeln(t,s[0]); pc(['a',s[0],d[1]]); writeln(t);
  ps(['x',s[0]]); writeln(t,s[0]);
  SetLength(r,2); r[0].a:=1; SetLength(e,2); e[0]:=[1]; SetLength(f,2); f[1]:='old'; SetLength(w,1); w[0]:='o'; fr[1].a:=2; ff[2]:='older';
  pr1(r); pr1(fr); pe(e); pf(f); pf(ff); pw(w); pf2(f); write(t); pf2(ff); writeln(t);
  writeln(r[0].a,fr[1].a,' ',7 in e[0],' ',f[1],' ',ff[2],' ',w[0]);
end.
