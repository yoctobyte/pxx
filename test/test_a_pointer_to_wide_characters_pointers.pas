{ PPWideChar, THelpContext }
{$mode objfpc} uses Classes; var h: THelpContext; w: PWideChar; pw: PPWideChar; u: array[0..2] of WideChar = ('a','b',#0); begin h := 5; w := @u[0]; pw := @w; writeln(h, pw^[1], pw^^, SizeOf(h)); Inc(pw^); writeln(pw^^); end.
