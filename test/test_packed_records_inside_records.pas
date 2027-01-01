program test_packed_records_inside_records;
{ The alignment of a packed record as a field: what the places of its own
  fields keep, as in fpc. Sizes, then offsets. }
 {$mode objfpc}{$H+}
type
 P1 = packed record a: Byte; end; P2 = packed record a: Word; b: Byte; end; P4 = packed record a: LongInt; b: Byte; end; P8 = packed record a: Int64; b: Byte; end;
 B4 = packed record b: Byte; a: LongInt; end; B8 = packed record b: Byte; a: Double; end; S1 = packed record a: string; b: Byte; end;
 C4 = packed record b: Byte; c: Byte; d: word; a: LongInt; end;
 N4 = packed record b: Byte; r: record a: LongInt; end; end; A4 = packed record x: array[0..1] of LongInt; b: byte; end;
 generic R<T> = record x: Byte; y: T; z: Byte; end;
 R1 = specialize R<P1>; R2 = specialize R<P2>; R4 = specialize R<P4>; R8 = specialize R<P8>; Q4 = specialize R<B4>; Q8 = specialize R<B8>; QS = specialize R<S1>; QC = specialize R<C4>; QN = specialize R<N4>; QA = specialize R<A4>;
 W4 = record x: Byte; y: array[0..1] of P4; z: Byte; end;
 V4 = record x: Byte; case Byte of 0: (y: P4); 1: (q: Byte); end;
 G4 = packed record x: Byte; y: P4; z: Byte; end;
 TC = class x: Byte; y: P8; z: Byte; end;
 TO1 = P4; RO = record x: Byte; y: TO1; z: Byte; end;
{$packrecords 1}
 K4 = record a: LongInt; b: Byte; end;
{$packrecords 2}
 K8 = record b: Byte; a: Int64; end;
{$packrecords c}
 CP = record x: Byte; y: P4; z: Byte; end;
{$packrecords default}
 RK = record x: Byte; y: K4; z: Byte; end; RK8 = record x: Byte; y: K8; z: Byte; end;
var c: TC; r1v: R1; r2v: R2; r4v: R4; r8v: R8; q4v: Q4; q8v: Q8; w4v: W4; v4v: V4;
begin
 writeln(sizeof(R1), ' ', sizeof(R2), ' ', sizeof(R4), ' ', sizeof(R8), ' ', sizeof(Q4), ' ', sizeof(Q8), ' ', sizeof(QS), ' ', sizeof(QC), ' ', sizeof(QN), ' ', sizeof(QA));
 writeln(sizeof(W4), ' ', sizeof(V4), ' ', sizeof(G4), ' ', sizeof(RO), ' ', sizeof(CP), ' ', sizeof(RK), ' ', sizeof(RK8), ' ', sizeof(K8));
 writeln(ptruint(@r1v.y) - ptruint(@r1v), ' ', ptruint(@r2v.y) - ptruint(@r2v), ' ', ptruint(@r4v.y) - ptruint(@r4v), ' ', ptruint(@r8v.y) - ptruint(@r8v), ' ', ptruint(@q4v.y) - ptruint(@q4v), ' ', ptruint(@q8v.y) - ptruint(@q8v), ' ', ptruint(@w4v.y) - ptruint(@w4v), ' ', ptruint(@v4v.y) - ptruint(@v4v));
 c := TC.create; writeln(ptruint(@c.y) - ptruint(@c.x), ' ', ptruint(@c.z) - ptruint(@c.x));
end.
