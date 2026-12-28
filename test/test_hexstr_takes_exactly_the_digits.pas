{ HexStr with SysUtils, HexStr of a pointer }
uses SysUtils; begin WriteLn(HexStr(255,1), ' ', HexStr(-1,4), HexStr(Pointer($1234)), HexStr(5, 3)); end.
