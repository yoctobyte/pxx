# SPDX-License-Identifier: MPL-2.0
# srv2.py PORT CERT KEY: a TLS server with several ways to behave; the first line asks for one
import asyncio, ssl, sys
port = int(sys.argv[1]); ctx = ssl.create_default_context(ssl.Purpose.CLIENT_AUTH); ctx.load_cert_chain(sys.argv[2], sys.argv[3])
async def serve(r, w):
    try:
        what = (await r.readline()).split()
        if what[0] == b"echo":
            while d := await r.read(65536): w.write(d); await w.drain()
        elif what[0] == b"big":
            n = int(what[1]); block = bytes(range(256)) * 256
            while n > 0: w.write(block[:n]); n -= len(block); await w.drain()
        elif what[0] == b"count":
            n = 0; want = int(what[1])
            while n < want: n += len(await r.read(65536))
            w.write(b"got %d\n" % n)
        elif what[0] == b"drop":
            w.write(b"part"); await w.drain(); w.transport.abort(); return
        elif what[0] == b"wait": await asyncio.sleep(30)
        w.close(); await w.wait_closed()
    except (OSError, ssl.SSLError): pass
async def plain(r, w):
    # STARTTLS: a greeting, then TLS over the same connection
    what = await r.readline()
    if what == b"NEVER\n": await asyncio.sleep(20); return
    if what == b"INJECT\n": w.write(b"ready\nevil\n"); await w.drain(); await asyncio.sleep(1); w.close(); return
    w.write(b"ready\n"); await w.drain()
    await w.start_tls(ctx); await serve(r, w)
async def main():
    a = await asyncio.start_server(serve, "127.0.0.1", port, ssl=ctx); b = await asyncio.start_server(plain, "127.0.0.1", port + 1)
    print("up", flush=True); await asyncio.sleep(1500)
asyncio.run(main())
