{ with directives in them }
{$mode objfpc}{$H+}{$MACRO ON}
{$define some}
{$ifdef some} {$define kind := packed} {$define W := Byte} {$else} {$define kind := (**)} {$define W := LongInt} {$endif}
{$define nothing := (**)} {$define N := 3 } { a note }
{$define decls := 
  const lo = -( N + 2 );  // it's a comment
    hi = {$ifopt r+} 10 {$else} 20 {$endif};
  type TR = kind record a: W; b: LongInt; end;
}
decls
{$define say := WriteLn(} {$define twice := N * 2}
procedure P; nothing begin say 'say ', twice); end;
{$define N := 7}
var r: TR; begin P; WriteLn(lo, ' ', hi, ' ', SizeOf(r), ' ', N, ' ', twice, ' ', 'N twice');
{$undef N} WriteLn({$ifdef N} 1 {$else} 2 {$endif}); {$define V := 5} {$if V > 4} WriteLn('gt'); {$endif} {$if V = 5} WriteLn('eq'); {$endif} {$ifdef V} WriteLn('def'); {$endif} {$if defined(V)} WriteLn('d2'); {$endif}
WriteLn({$I %LINE%}); end.
