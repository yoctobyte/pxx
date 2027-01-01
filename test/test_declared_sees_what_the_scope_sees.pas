program test_declared_sees_what_the_scope_sees; {$mode objfpc}
uses declared_scope_unit;
type MT = class mfld: Integer; procedure mnmeth; end; mainen = (me1, me2);
const MK = 1; var mainv: Integer;
procedure MT.mnmeth; begin end;
function mainf(mparm: Integer): Integer; var mloc: Integer;
  procedure inner; begin end;
begin mloc := mparm; inner; mainf := mloc; 
writeln('inside:');
{$if declared(TPubC)} write('TPubC '); {$endif}
{$if declared(fld)} write('fld '); {$endif}
{$if declared(meth)} write('meth '); {$endif}
{$if declared(TNest)} write('TNest '); {$endif}
{$if declared(KN)} write('KN '); {$endif}
{$if declared(prp)} write('prp '); {$endif}
{$if declared(TPubR)} write('TPubR '); {$endif}
{$if declared(rfld)} write('rfld '); {$endif}
{$if declared(vfld)} write('vfld '); {$endif}
{$if declared(TEn)} write('TEn '); {$endif}
{$if declared(enA)} write('enA '); {$endif}
{$if declared(enB)} write('enB '); {$endif}
{$if declared(TFn)} write('TFn '); {$endif}
{$if declared(fparm)} write('fparm '); {$endif}
{$if declared(PubK)} write('PubK '); {$endif}
{$if declared(PubV)} write('PubV '); {$endif}
{$if declared(PubA)} write('PubA '); {$endif}
{$if declared(PubB)} write('PubB '); {$endif}
{$if declared(PubF)} write('PubF '); {$endif}
{$if declared(parm)} write('parm '); {$endif}
{$if declared(vparm)} write('vparm '); {$endif}
{$if declared(TwinP)} write('TwinP '); {$endif}
{$if declared(TPrv)} write('TPrv '); {$endif}
{$if declared(PrvK)} write('PrvK '); {$endif}
{$if declared(PrvV)} write('PrvV '); {$endif}
{$if declared(PrvF)} write('PrvF '); {$endif}
{$if declared(loc)} write('loc '); {$endif}
{$if declared(declared_scope_unit)} write('du '); {$endif}
{$if declared(mloc)} write('mloc '); {$endif}
{$if declared(mparm)} write('mparm '); {$endif}
{$if declared(MT)} write('MT '); {$endif}
{$if declared(mfld)} write('mfld '); {$endif}
{$if declared(mnmeth)} write('mnmeth '); {$endif}
{$if declared(MK)} write('MK '); {$endif}
{$if declared(mainf)} write('mainf '); {$endif}
{$if declared(mainv)} write('mainv '); {$endif}
{$if declared(later)} write('later '); {$endif}
{$if declared(mainen)} write('mainen '); {$endif}
{$if declared(inner)} write('inner '); {$endif}
writeln; end;
{$if declared(mloc)} const lv = 1; {$else} const lv = 0; {$endif}
begin mainf(1); writeln('main:');
{$if declared(TPubC)} write('TPubC '); {$endif}
{$if declared(fld)} write('fld '); {$endif}
{$if declared(meth)} write('meth '); {$endif}
{$if declared(TNest)} write('TNest '); {$endif}
{$if declared(KN)} write('KN '); {$endif}
{$if declared(prp)} write('prp '); {$endif}
{$if declared(TPubR)} write('TPubR '); {$endif}
{$if declared(rfld)} write('rfld '); {$endif}
{$if declared(vfld)} write('vfld '); {$endif}
{$if declared(TEn)} write('TEn '); {$endif}
{$if declared(enA)} write('enA '); {$endif}
{$if declared(enB)} write('enB '); {$endif}
{$if declared(TFn)} write('TFn '); {$endif}
{$if declared(fparm)} write('fparm '); {$endif}
{$if declared(PubK)} write('PubK '); {$endif}
{$if declared(PubV)} write('PubV '); {$endif}
{$if declared(PubA)} write('PubA '); {$endif}
{$if declared(PubB)} write('PubB '); {$endif}
{$if declared(PubF)} write('PubF '); {$endif}
{$if declared(parm)} write('parm '); {$endif}
{$if declared(vparm)} write('vparm '); {$endif}
{$if declared(TwinP)} write('TwinP '); {$endif}
{$if declared(TPrv)} write('TPrv '); {$endif}
{$if declared(PrvK)} write('PrvK '); {$endif}
{$if declared(PrvV)} write('PrvV '); {$endif}
{$if declared(PrvF)} write('PrvF '); {$endif}
{$if declared(loc)} write('loc '); {$endif}
{$if declared(declared_scope_unit)} write('du '); {$endif}
{$if declared(mloc)} write('mloc '); {$endif}
{$if declared(mparm)} write('mparm '); {$endif}
{$if declared(MT)} write('MT '); {$endif}
{$if declared(mfld)} write('mfld '); {$endif}
{$if declared(mnmeth)} write('mnmeth '); {$endif}
{$if declared(MK)} write('MK '); {$endif}
{$if declared(mainf)} write('mainf '); {$endif}
{$if declared(mainv)} write('mainv '); {$endif}
{$if declared(later)} write('later '); {$endif}
{$if declared(mainen)} write('mainen '); {$endif}
{$if declared(inner)} write('inner '); {$endif}
writeln; writeln(lv); end.
var later: Integer;
