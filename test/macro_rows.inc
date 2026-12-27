type _TL_ = class F: _E_; function N: string; procedure P(v: _E_); end;
function _TL_.N: string; begin {$IF _TL_=TL2} Result := 'two ' {$ELSE} Result := 'other ' {$ENDIF} + ClassName; end;
procedure _TL_.P(v: _E_); begin F := v; WriteLn(SizeOf(_E_), ' ', F); end;
