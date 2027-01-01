unit declared_scope_unit; {$mode objfpc}
interface
type TPubC = class fld: Integer; procedure meth; type TNest = Integer; const KN = 3; property prp: Integer read fld; end;
  TPubR = record rfld: Integer; case Boolean of true: (vfld: Integer); end; TEn = (enA, enB); TFn = function(fparm: Integer): Integer;
const PubK = 1; var PubV: Integer; PubA, PubB: Integer;
function PubF(parm: Integer; var vparm: Integer): Integer;
procedure TwinP;
implementation
type TPrv = Integer; const PrvK = 2; var PrvV: Integer;
function PrvF: Integer; var loc: Integer; begin loc := 1; PrvF := loc; end;
function PubF(parm: Integer; var vparm: Integer): Integer; begin PubF := PrvF; end;
procedure TwinP; begin end;
procedure TPubC.meth; begin end;
end.
