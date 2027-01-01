program test_function_results_that_are_arrays_of_char; {$mode objfpc}{$H+} uses sysutils; var kase: Integer; type CA = array[0..9] of Char; CB = array[1..4] of Char; T = class function m: CA; virtual; function n: CB; class function c: CA; end; TF = function: CA;
var x: CA; s: string; o: T; f: TF; cnt: Integer; sh: string[20]; y: CA;
function T.m: CA; begin inc(cnt); result := x; end; function T.n: CB; begin inc(cnt); result := 'full'; end; class function T.c: CA; begin result := x; end;
function fca: CA; begin inc(cnt); result := x; end; procedure ps(const q: string); begin writeln('ps ', q, ' ', length(q)); end;
procedure main;
begin case kase of 0: begin s := fca; writeln(s); s := s + fca; writeln(s); s := fca + s; writeln(s); end; 1: begin writeln(fca); writeln(fca, o.n, '|'); end; 2: begin s := o.m; writeln(s); s := s + o.m + o.n; writeln(s); end; 3: begin s := o.n + '>' + T.c; writeln(s); end; 4: begin ps(fca); ps(o.m); ps(o.n); end; 5: begin if fca = 'hello' then writeln('eq'); if fca = x then writeln('eq2'); if fca <> o.m then writeln('ne'); end; 6: begin sh := fca; writeln(sh); sh := sh + fca; writeln(sh); end; 7: begin s := f(); writeln(s); s := s + f(); writeln(s, f()); end; 8: begin y := fca; writeln(y); y := o.m; writeln(y); end; 9: begin s := string(fca); writeln(s, length(string(o.n))); s := string(o.m) + string(fca); writeln(s); end; 10: begin writeln(upcase(fca), pos('l', fca), copy(fca, 2, 2)); end; 11: for cnt := 1 to 3 do begin s := '<'; s := s + T.c; writeln(s); end; end; writeln(cnt);
end;
begin x := 'hello'; o := T.Create; f := @fca; cnt := 0;
  for kase := 0 to 11 do main;
end.
