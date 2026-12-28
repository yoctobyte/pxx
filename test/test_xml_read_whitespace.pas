{ XMLRead: blanks between nodes }
{$mode objfpc}{$H+}
uses DOM, XMLRead, Classes, SysUtils;
procedure Dump(n: TDOMNode); var c: TDOMNode; begin if n.NodeType = 3 then Write('[', StringReplace(n.NodeValue, #10, '\n', [rfReplaceAll]), ']') else begin Write('(', n.NodeName, ':', n.NodeValue); c := n.FirstChild; while c <> nil do begin Dump(c); c := c.NextSibling; end; Write(')'); end; end;
procedure P(const s: string); var d: TXMLDocument; m: TStringStream; begin m := TStringStream.Create(s); d := nil; try ReadXMLFile(d, m); Dump(d); WriteLn; except on e: Exception do WriteLn(e.Message); end; d.Free; m.Free; end;
begin
  P('<c> x</c>'); P('<c><d/> x</c>'); P('<c>'#10' x </c>'); P('<c> &amp;x</c>'); P('<c> <!--q--> x</c>'); P('<c>  </c>'); P('<c><![CDATA[ ]]> </c>'); P('<c> <![CDATA[ a]]> b</c>'); P('<c>x <d/> <e/> y</c>'); P('<c>&#32;&#32;x</c>'); P('<c>&#32;</c>'); P('<c> '#13#10' x'#13'y </c>'); P('<c xml:space="preserve"> <d/> x </c>'); P('<c><d> x</d> y</c>'); P('<!DOCTYPE c [<!ENTITY e " v ">]><c> &e; w</c>'); P('<a>1<!--c-->2</a>'); P('<a> <?p?> 2</a>'); P('<a>x&lt;</a>'); P('<a> &lt; </a>');
end.
