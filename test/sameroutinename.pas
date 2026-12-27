unit sameroutinename;
interface
procedure Say(x: Integer; const s: string);
implementation
procedure Say(x: Integer; const s: string); begin WriteLn(x, s); end;
end.
