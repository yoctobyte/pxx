{ with SysUtils used }
uses SysUtils; const K = ((5 + 3) * 2); L = ((5 + 3) div 4) - 1; M = ((2.5 + 1) * 2); type T = array[0..((K) - 1)] of Byte; begin WriteLn(K, ' ', L, ' ', M:0:1, ' ', SizeOf(T)); end.
