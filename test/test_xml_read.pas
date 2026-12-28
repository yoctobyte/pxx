{ XMLRead: trees, options, errors }
{$mode objfpc}{$H+}
uses DOM, XMLRead, XMLWrite, Classes, SysUtils;
procedure Dump(n: TDOMNode; ind: Integer); var i: Integer; c: TDOMNode; begin Write('': ind, n.NodeType, ' ', n.NodeName, ' [', StringReplace(StringReplace(n.NodeValue, #10, '\n', [rfReplaceAll]), #9, '\t', [rfReplaceAll]), ']'); if n.Attributes <> nil then for i := 0 to n.Attributes.Length - 1 do Write(' ', n.Attributes[i].NodeName, '=[', StringReplace(n.Attributes[i].NodeValue, #10, '\n', [rfReplaceAll]), ']'); if n.NamespaceURI <> '' then Write(' ns=', n.NamespaceURI, ' ', n.Prefix, ' ', n.LocalName); WriteLn; c := n.FirstChild; while c <> nil do begin Dump(c, ind + 2); c := c.NextSibling; end; end;
procedure P(const s: string; out_: Boolean = False);
var d: TXMLDocument; m, o: TStringStream;
begin
  m := TStringStream.Create(s); d := nil;
  try ReadXMLFile(d, m); Write('ok v=', d.XMLVersion, ' enc=', d.XMLEncoding, ' in=', d.InputEncoding, ' sa=', d.XMLStandalone); WriteLn; Dump(d, 0); if out_ then begin o := TStringStream.Create(''); WriteXMLFile(d, o); Write(o.DataString); o.Free; end;
  except on e: EXMLReadError do WriteLn(e.ClassName, ' sev=', Ord(e.Severity), ' ', e.Line, ':', e.LinePos, ' {', e.ErrorMessage, '} ', e.Message); on e: Exception do WriteLn(e.ClassName, ' ', e.Message); end;
  d.Free; m.Free;
end;
var d: TXMLDocument; pr: TDOMParser; src: TXMLInputSource; l: TStringList; m: TStringStream; e: TDOMElement;
begin
  P('<a/>'); P('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'#13#10'<!-- c --><zz abc="1" zz="2" b=''3''>  <b/>'#10'  text &lt;&amp;&gt;&quot;&apos;&#65;&#x42; <![CDATA[<raw>&]]> tail '#10'<?pi some data ?></zz><!--end-->'#10, True);
  P('<a x="1  2'#10'3'#9'4 &#10;5 &lt;"> <b> </b> <c>  x  </c></a>', True); P('<p:a xmlns:p="urn:p" xmlns="urn:d" p:q="1" r="2"><b/><p:c/></p:a>', True);
  P('<!DOCTYPE html [<!ENTITY me "My <b>Ent</b>"><!ENTITY s ''x''><!ELEMENT html ANY><!ATTLIST html lang CDATA "en">]><html>&me;-&s;</html>', True); P('<!DOCTYPE a PUBLIC "pub" "sys.dtd"><a/>'); P('<!DOCTYPE a SYSTEM "nofile.dtd"><a/>', True);
  P(''); P('   '); P('text'); P('<a>'); P('<a></b>'); P('<a><b></a>'); P('<a x=1/>'); P('<a x="1" x="2"/>'); P('<a x="1"y="2"/>'); P('<a>&nope;</a>'); P('<a>& b</a>'); P('<a/><b/>'); P('<a/>junk'); P('<a b/>'); P('<a b="<"/>'); P('<a><!-- a -- b --></a>'); P('<a>]]></a>'); P('< a/>'); P('<a'); P('<a x="1'); P('<a><!-- x'); P('<a><![CDATA[ x'); P(' <?xml version="1.0"?><a/>'); P('<?xml version="3.0"?><a/>'); P('<?xml encoding="utf-8"?><a/>'); P('<?xml version="1.0" encoding="nope"?><a/>'); P('<a>&#0;</a>'); P('<a>&#xZZ;</a>'); P('<a>'#1'</a>'); P('<a p:x="1"/>'); P('<p:a/>'); P('<a>'#10#10'  <b c="d">'#10'</c></a>'); P('<?xml version="1.0" encoding="iso-8859-1"?><a>'#$41'</a>', True); P('<a></a >'); P('<a><?xml v?></a>'); P('<a>&#65</a>'); P('<a:b:c/>'); P('<-a/>'); P('<!DOCTYPE a><b/>'); P('<a></a');
  pr := TDOMParser.Create; WriteLn(pr.Options.PreserveWhitespace, pr.Options.Validate, pr.Options.ExpandEntities, pr.Options.IgnoreComments, pr.Options.CDSectionsAsText, pr.Options.Namespaces, pr.Options.DisallowDoctype, pr.Options.MaxChars);
  pr.Options.PreserveWhitespace := True; pr.Options.IgnoreComments := True; pr.Options.CDSectionsAsText := True; pr.Options.Namespaces := True; pr.Options.ExpandEntities := True; src := TXMLInputSource.Create('<p:a xmlns:p="u">  <!--c--> <b/>x<![CDATA[y]]>z</p:a>'); pr.Parse(src, d); Dump(d, 0); src.Free; d.Free;
  src := TXMLInputSource.Create('<!DOCTYPE a [<!ENTITY me "My <b>Ent</b>">]><a>1&me;2</a>'); pr.Parse(src, d); Dump(d, 0); src.Free; d.Free; pr.Free;
  d := TXMLDocument.Create; e := d.CreateElement('r'); d.AppendChild(e); m := TStringStream.Create('one<x/>two<y>3</y>'); ReadXMLFragment(e, m); m.Free; Dump(d, 0); WriteXMLFile(d, 'x2.tmp'); d.Free; ReadXMLFile(d, 'x2.tmp'); Dump(d, 0); d.Free; l := TStringList.Create; l.LoadFromFile('x2.tmp'); Write(l.Text); l.Free; DeleteFile('x2.tmp'); try ReadXMLFile(d, 'nofile.xml'); except on x: Exception do WriteLn(x.ClassName, ' ', x.Message); end;
end.
