{$mode objfpc}{$H+}{$modeswitch advancedrecords}
program test_method_overload_param_identity;
type TE = (ea, eb); TF = (fa, fb);
  I1 = interface procedure M(x: Pointer); overload; procedure M(x: PChar); overload; procedure N(x: LongInt); overload; procedure N(x: TE); overload; end;
  TC = class(TInterfacedObject, I1)
    procedure M(x: Pointer); overload; procedure M(x: PChar); overload;
    procedure N(x: LongInt); overload; procedure N(x: TE); overload;
    class procedure K(x: TE); overload; class procedure K(x: TF); overload;
    procedure V(x: TE; y: Pointer); overload; virtual; procedure V(x: TF; y: Pointer); overload; virtual;
  end;
  TD = class(TC) procedure V(x: TE; y: Pointer); overload; override; end;
  TR = record a: Integer;
    procedure M(x: Pointer); overload; procedure M(x: PChar); overload;
    procedure N(x: LongInt); overload; procedure N(x: TE); overload; procedure N(x: TF); overload;
  end;
procedure TC.M(x: Pointer); begin Write('p '); end;
procedure TC.M(x: PChar); begin Write('c '); end;
procedure TC.N(x: LongInt); begin Write('i '); end;
procedure TC.N(x: TE); begin Write('e '); end;
class procedure TC.K(x: TE); begin Write('e '); end;
class procedure TC.K(x: TF); begin Write('f '); end;
procedure TC.V(x: TE; y: Pointer); begin Write('Ve '); end;
procedure TC.V(x: TF; y: Pointer); begin Write('Vf '); end;
procedure TD.V(x: TE; y: Pointer); begin Write('De '); end;
procedure TR.M(x: Pointer); begin Write('p '); end;
procedure TR.M(x: PChar); begin Write('c '); end;
procedure TR.N(x: LongInt); begin Write('i '); end;
procedure TR.N(x: TE); begin Write('e '); end;
procedure TR.N(x: TF); begin Write('f '); end;
var o: TC; i: I1; r: TR; p: Pointer; c: PChar; e: TE; f: TF; n: LongInt;
begin
  o := TD.Create; i := o; p := nil; c := 'x'; e := eb; f := fb; n := 1; r.a := 0;
  o.M(p); o.M(c); o.M(@n); o.N(n); o.N(e); o.N(1); o.N(ea); WriteLn;
  o.K(e); o.K(f); TC.K(fa); o.V(e, p); o.V(f, p); WriteLn;
  i.M(p); i.M(c); i.N(n); i.N(e); WriteLn;
  r.M(p); r.M(c); r.N(n); r.N(e); r.N(f); WriteLn;
end.
