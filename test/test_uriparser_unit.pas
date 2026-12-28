{ taking URIs apart, building and resolving them }
{$mode objfpc}{$H+}
uses SysUtils, uriparser;
procedure P(const s: string); var u: TURI; begin u := ParseURI(s); WriteLn(s, ' => ', u.Protocol, '|', u.Username, '|', u.Password, '|', u.Host, '|', u.Port, '|', u.Path, '|', u.Document, '|', u.Params, '|', u.Bookmark, '|', u.HasAuthority, ' => ', EncodeURI(u)); end;
procedure R(const b, x: string); var o: string; begin o := ''; WriteLn(b, ' + ', x, ' = ', ResolveRelativeURI(b, x, o), ' ', o); end;
procedure F(const x: string); var o: string; begin o := ''; WriteLn(x, ' ', URIToFilename(x, o), ' ', o, ' ', FilenameToURI(x), ' ', FilenameToURI(x, False), ' ', IsAbsoluteURI(x)); end;
var u: TURI;
begin
  P('http://user:pass@www.example.com:8080/a/b/doc.html?x=1&y=2#mark'); P('http://host'); P('http://host/'); P('https://host/path/'); P('ftp://me@h/x%20y/z%2B.txt?q=%26a#b%20c'); P('mailto:joe@example.com'); P('file:///etc/passwd'); P('/rel/path?x'); P('doc.html'); P('a/b/../c'); P('http://[::1]:81/x'); P('http://h:abc/x'); P('//host/x'); P(''); P('#frag'); P('?q'); P('http://h?q=1'); P('c:\dir\x.txt'); P('x-y.z+1:rest'); P('http://a@b@c/x'); P('http://h/a:b'); P('http://u:p:q@h:1/');P('http://h/p?a?b#c#d');
  u := ParseURI('host/doc', 'http', 80); WriteLn(u.Protocol, u.Host, u.Port, u.Path, u.Document); u := ParseURI('http://h/a%20b', False); WriteLn(u.Document, EncodeURI(u));
  R('http://a/b/c/d;p?q', 'g'); R('http://a/b/c/d;p?q', './g'); R('http://a/b/c/d;p?q', 'g/'); R('http://a/b/c/d;p?q', '/g'); R('http://a/b/c/d;p?q', '//g'); R('http://a/b/c/d;p?q', '?y'); R('http://a/b/c/d;p?q', 'g?y'); R('http://a/b/c/d;p?q', '#s'); R('http://a/b/c/d;p?q', '..'); R('http://a/b/c/d;p?q', '../g'); R('http://a/b/c/d;p?q', '../../g'); R('http://a/b/c/d;p?q', '../../../g'); R('http://a/b/c/d;p?q', ''); R('http://a/b/c/d;p?q', '.'); R('http://a/b/c/d;p?q', 'http://z/y'); R('http://a/b/c/d;p?q', 'mailto:x'); R('rel/a', 'b'); R('', 'b');
  F('/etc/a b#c.txt'); F('file:///etc/a%20b'); F('file://localhost/x'); F('x.txt'); F('http://h/x'); F('../y'); F('c:/x'); F('file:/etc/q'); F('file://srv/x');
end.
