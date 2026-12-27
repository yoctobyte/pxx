{ set, not set, a prefix }
uses baseunix, sysutils; begin WriteLn(fpgetenv('NOPE_X') = nil, ' ', StrPas(fpgetenv('HOME')) = GetEnvironmentVariable('HOME'), ' ', fpgetenv('HOM') = nil); end.
