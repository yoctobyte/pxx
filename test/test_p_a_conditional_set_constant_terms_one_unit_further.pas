{ `{$if X in S}` where S is declared one unit away and S's TERMS one unit
  further (FPC nld.pas:700 asks `cs_opt_use_load_modify_store in
  supported_optimizerswitches`, a cpuinfo set over globtype's sets). The
  probe lexes the units the set's unit names, one hop, at the same depth.
  Answers checked against fpc 3.2.2.
  bug-p-a-conditional-set-constant-whose-terms-live-two-units-away-declines }
program test_p_a_conditional_set_constant_terms_one_unit_further;
uses condset2_base, condset2_mid;
var fails: Integer;
procedure check(got, want: Boolean; const what: string);
begin
  if got <> want then begin WriteLn('FAIL ', what); Inc(fails); end;
end;
begin
  fails := 0;
{$if sw_a in Supported} check(True, True, 'sw_a'); {$else} check(False, True, 'sw_a'); {$endif}
{$if sw_b in Supported} check(True, False, 'sw_b'); {$else} check(False, False, 'sw_b'); {$endif}
{$if sw_c in Supported} check(True, True, 'sw_c'); {$else} check(False, True, 'sw_c'); {$endif}
{$if sw_d in Supported} check(True, False, 'sw_d'); {$else} check(False, False, 'sw_d'); {$endif}
{$if sw_e in Supported} check(True, True, 'sw_e'); {$else} check(False, True, 'sw_e'); {$endif}
{$if sw_c in Level2} check(True, True, 'sw_c one hop'); {$else} check(False, True, 'sw_c one hop'); {$endif}
  WriteLn('fails=', fails);
  WriteLn('CONDSET2 OK');
end.
