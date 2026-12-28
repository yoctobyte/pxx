{ DOM and XMLWrite }
{$mode objfpc}{$H+}
uses DOM, XMLRead, XMLWrite, Classes, SysUtils;
procedure W(n: TDOMNode; const t: string = ''); var s: TStringStream; begin s := TStringStream.Create(''); if n is TXMLDocument then WriteXMLFile(TXMLDocument(n), s) else WriteXML(n, s); WriteLn('--', t); WriteLn(StringReplace(s.DataString, #13, '\r', [rfReplaceAll]), '|'); s.Free; end;
procedure Dump(n: TDOMNode; ind: Integer); var i: Integer; c: TDOMNode; begin Write('': ind, n.ClassName, ' ', n.NodeType, ' ', n.NodeName, ' [', StringReplace(n.NodeValue, #10, '\n', [rfReplaceAll]), '] kids=', n.HasChildNodes); if n.Attributes <> nil then for i := 0 to n.Attributes.Length - 1 do Write(' ', n.Attributes[i].NodeName, '=', n.Attributes[i].NodeValue); WriteLn; c := n.FirstChild; while c <> nil do begin Dump(c, ind + 2); c := c.NextSibling; end; end;
var d, d2: TXMLDocument; r, e, e2: TDOMElement; a: TDOMAttr; t: TDOMText; n: TDOMNode; l: TDOMNodeList; f: TDOMDocumentFragment; i: Integer;
procedure Bad(k: Integer);
begin
  try
    case k of 1: d.AppendChild(d.CreateElement('two')); 2: r.AppendChild(r); 3: r.RemoveChild(d.CreateElement('q')); 4: d.CreateElement('1a'); 5: d.CreateAttribute('a b'); 6: e.AppendChild(r); 7: r.InsertBefore(d.CreateElement('z'), d.CreateElement('y')); 8: r.SetAttributeNode(e.GetAttributeNode('id')); 9: r.AppendChild(d2.CreateElement('o')); 10: r.Attributes.RemoveNamedItem('nope'); 11: r.RemoveAttribute('nope'); 12: r.SetAttribute('9', 'x'); 13: d.AppendChild(d.CreateTextNode('x')); 14: t.SplitText(99); 15: t.InsertData(50, 'x'); 17: d.CreateElementNS('', 'a:b'); 18: t.AppendChild(d.CreateTextNode('q')); 19: r.NodeValue := 'zz'; 20: d.CreateElement(''); 21: d.CreateComment('a--b'); 22: d.CreateProcessingInstruction('xml', 'q'); end;
    WriteLn(k, ' ok');
  except on x: EDOMError do WriteLn(k, ' ', x.ClassName, ' ', x.Code, ' ', x.Message); on x: Exception do WriteLn(k, ' ', x.ClassName, ' ', x.Message); end;
end;
begin
  d := TXMLDocument.Create; d2 := TXMLDocument.Create; W(d, 'empty'); r := d.CreateElement('root'); d.AppendChild(r); W(d, 'root');
  r.SetAttribute('zeta', '1'); r.SetAttribute('a', 'x<y>&"''z'#10#9'k'); r['bb'] := '2'; r.SetAttribute('ab', '3'); e := d.CreateElement('kid'); e['id'] := 'k1'; r.AppendChild(e); t := d.CreateTextNode('some <text> & more "q" '#13#10'line'); e.AppendChild(t); W(d, 'attrs');
  e2 := d.CreateElement('empty'); r.InsertBefore(e2, e); r.AppendChild(d.CreateComment(' note ')); r.AppendChild(d.CreateCDATASection('a<b]]>c')); r.AppendChild(d.CreateElement('last')); W(d, 'mixed'); e.AppendChild(d.CreateProcessingInstruction('php', 'echo 1')); d.InsertBefore(d.CreateComment('top'), r); d.InsertBefore(d.CreateProcessingInstruction('xml-stylesheet', 'href="a"'), r); W(d, 'pi'); Dump(d, 0);
  WriteLn(r.GetAttribute('nope'), '|', r.HasAttribute('a'), r.hasAttribute('b'), r.HasAttributes, e2.HasAttributes, r.Attributes.Length, e2.Attributes.Length, r.TextContent, '|', e.TextContent);
  for i := 1 to 22 do Bad(i);
  l := r.ChildNodes; WriteLn(l.Count, ' ', l[0].NodeName, ' ', l.Item[1].NodeName, ' ', l[99] = nil); n := r.RemoveChild(e2); WriteLn(l.Count, ' ', n.ParentNode = nil, ' ', n.NextSibling = nil); r.AppendChild(n); l.Free; l := d.GetElementsByTagName('*'); Write(l.Length, ':'); for i := 0 to l.Count - 1 do Write(' ', l[i].NodeName); WriteLn; l.Free; l := r.GetElementsByTagName('kid'); WriteLn(l.Count); l.Free;
  WriteLn(r.FindNode('kid') = e, r.FindNode('KID') = nil, d.DocumentElement = r, e.ParentNode = r, r.ParentNode = d, d.ParentNode = nil, e.OwnerDocument = d, e.PreviousSibling = nil, r.LastChild.NodeName, d.FirstChild.NodeName, d.DocType = nil, d.NodeName, d.OwnerDocument = d);
  n := r.CloneNode(False); W(n, 'shallow'); n.Free; n := r.CloneNode(True); W(n, 'deep'); n.Free; n := d2.ImportNode(r, True); d2.AppendChild(n); W(d2, 'import'); WriteLn(n.OwnerDocument = d2);
  f := d.CreateDocumentFragment; f.AppendChild(d.CreateElement('f1')); f.AppendChild(d.CreateElement('f2')); r.InsertBefore(f, r.FirstChild); WriteLn(f.HasChildNodes); f.Free; r.ReplaceChild(d.CreateElement('new'), e).Free; W(d, 'frag'); r.TextContent := 'only & text'; W(d, 'textc'); r.TextContent := ''; W(d); a := r.GetAttributeNode('a'); WriteLn(a.Name, a.Specified, a.OwnerElement = r, a.Value); a.Value := 'new'; r.RemoveAttribute('zeta'); r.RemoveAttributeNode(r.GetAttributeNode('bb')).Free; W(d);
  t := d.CreateTextNode('hello world'); r.AppendChild(t); t.SplitText(5).InsertData(0, '++'); WriteLn(r.ChildNodes.Count, t.Data, '|', t.NextSibling.NodeValue); r.Normalize; WriteLn(r.ChildNodes.Count, t.Data, t.Length, t.SubstringData(1, 3)); t.DeleteData(0, 2); t.AppendData('!'); t.ReplaceData(0, 1, 'L'); WriteLn(t.Data); W(r, 'elem'); d.XMLVersion := '1.1'; d.XMLStandalone := True; W(d, 'v11'); r.AppendChild(d.CreateTextNode('uv')); W(r, 'utf8'); d.Free; d2.Free;
end.
