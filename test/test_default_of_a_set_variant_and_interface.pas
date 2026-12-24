uses Variants; type TS = set of 0..40; var v: Variant; s: TS; w: WideString; f: Single; i: IInterface;
begin v := 5; v := Default(Variant); WriteLn(VarIsEmpty(v)); w := 'x'; w := Default(WideString); WriteLn(Length(w)); f := 1; f := Default(Single); WriteLn(f:0:1); i := Default(IInterface); WriteLn(i = nil); s := [1]; s := Default(TS); WriteLn(s = []); end.
