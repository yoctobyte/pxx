{ pipes that are ready and not }
{$mode objfpc}
uses BaseUnix;
var p, q: TFilDes; r, w: TFDSet; tv: TTimeVal; pf: array[0..1] of tpollfd; c: Char;
begin
  fpPipe(p); fpPipe(q); c := 'x';
  WriteLn(SizeOf(TFDSet), ' ', FD_MAXFDSET, ' ', SizeOf(tpollfd));
  fpFD_ZERO(r); fpFD_SET(p[0], r); fpFD_SET(q[0], r); fpFD_ZERO(w); fpFD_SET(p[1], w);
  tv.tv_sec := 0; tv.tv_usec := 1000;
  WriteLn(fpSelect(q[1] + 1, @r, @w, nil, @tv), fpFD_ISSET(p[0], r), fpFD_ISSET(p[1], w));
  fpWrite(q[1], c, 1); fpFD_ZERO(r); fpFD_SET(p[0], r); fpFD_SET(q[0], r);
  WriteLn(fpSelect(q[1] + 1, @r, nil, nil, 1000), fpFD_ISSET(p[0], r), fpFD_ISSET(q[0], r));
  fpFD_CLR(q[0], r); WriteLn(fpSelect(q[1] + 1, @r, nil, nil, 0), fpFD_ISSET(q[0], r), fpFD_SET(5000, r));
  pf[0].fd := p[0]; pf[0].events := POLLIN; pf[1].fd := q[0]; pf[1].events := POLLIN;
  WriteLn(fpPoll(@pf[0], 2, 10), ' ', pf[0].revents, ' ', pf[1].revents);
  fpClose(q[1]); fpRead(q[0], c, 1); fpFD_ZERO(r); fpFD_SET(q[0], r); WriteLn(c, fpSelect(q[0] + 1, @r, nil, nil, nil));
end.
