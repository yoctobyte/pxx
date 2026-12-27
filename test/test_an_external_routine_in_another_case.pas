{ names of externals ignore case }
function my_abs(i: LongInt): LongInt; cdecl; external 'c' name 'abs'; begin writeln(My_Abs(-3), MY_ABS(4)); end.
