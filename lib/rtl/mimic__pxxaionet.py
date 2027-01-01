# SPDX-License-Identifier: 0BSD
"""The half of asyncio that talks to sockets, pipes and processes: transports and
protocols, servers, streams, create_subprocess_*. The compiler takes these names
of asyncio from here, so that a program without them does not carry it.
"""
import os
import socket
import subprocess as _sub
from collections import deque
from typing import Any

import asyncio as _core
from asyncio import (CancelledError, get_running_loop, get_event_loop, Handle, iscoroutine,
                     iscoroutinefunction, BaseEventLoop, _set_unless_done, sleep, gather, shield)


# ---- transports and protocols ----------------------------------------------

class IncompleteReadError(EOFError):
    """The stream ended before the bytes that were asked for."""

    def __init__(self, partial: Any, expected: Any) -> None:
        r = "undefined" if expected is None else repr(expected)
        super().__init__("%d bytes read on a total of %s expected bytes" % (len(partial), r))
        self.partial: Any = partial
        self.expected: Any = expected


class LimitOverrunError(Exception):
    """The buffer limit was reached while looking for a separator."""

    def __init__(self, message: Any, consumed: Any) -> None:
        super().__init__(message)
        self.consumed: Any = consumed


class SendfileNotAvailableError(RuntimeError):
    """Sendfile cannot be used here."""


class BaseTransport:
    def __init__(self, extra: Any = None) -> None:
        self._extra: Any = {} if extra is None else extra

    def get_extra_info(self, name: Any, default: Any = None) -> Any:
        return self._extra.get(name, default)

    def is_closing(self) -> Any:
        raise NotImplementedError

    def close(self) -> None:
        raise NotImplementedError

    def set_protocol(self, protocol: Any) -> None:
        raise NotImplementedError

    def get_protocol(self) -> Any:
        raise NotImplementedError


class ReadTransport(BaseTransport):
    def is_reading(self) -> Any:
        raise NotImplementedError

    def pause_reading(self) -> None:
        raise NotImplementedError

    def resume_reading(self) -> None:
        raise NotImplementedError


class WriteTransport(BaseTransport):
    def set_write_buffer_limits(self, high: Any = None, low: Any = None) -> None:
        raise NotImplementedError

    def get_write_buffer_size(self) -> Any:
        raise NotImplementedError

    def get_write_buffer_limits(self) -> Any:
        raise NotImplementedError

    def write(self, data: Any) -> None:
        raise NotImplementedError

    def writelines(self, list_of_data: Any) -> None:
        self.write(b"".join(list_of_data))

    def write_eof(self) -> None:
        raise NotImplementedError

    def can_write_eof(self) -> Any:
        raise NotImplementedError

    def abort(self) -> None:
        raise NotImplementedError


class Transport(ReadTransport, WriteTransport):
    pass


class DatagramTransport(BaseTransport):
    def sendto(self, data: Any, addr: Any = None) -> None:
        raise NotImplementedError

    def abort(self) -> None:
        raise NotImplementedError


class SubprocessTransport(BaseTransport):
    def get_pid(self) -> Any:
        raise NotImplementedError

    def get_returncode(self) -> Any:
        raise NotImplementedError

    def get_pipe_transport(self, fd: Any) -> Any:
        raise NotImplementedError

    def send_signal(self, signal: Any) -> None:
        raise NotImplementedError

    def terminate(self) -> None:
        raise NotImplementedError

    def kill(self) -> None:
        raise NotImplementedError


class BaseProtocol:
    def connection_made(self, transport: Any) -> None:
        pass

    def connection_lost(self, exc: Any) -> None:
        pass

    def pause_writing(self) -> None:
        pass

    def resume_writing(self) -> None:
        pass


class Protocol(BaseProtocol):
    def data_received(self, data: Any) -> None:
        pass

    def eof_received(self) -> Any:
        pass


class BufferedProtocol(BaseProtocol):
    def get_buffer(self, sizehint: Any) -> Any:
        pass

    def buffer_updated(self, nbytes: Any) -> None:
        pass

    def eof_received(self) -> Any:
        pass


class DatagramProtocol(BaseProtocol):
    def datagram_received(self, data: Any, addr: Any) -> None:
        pass

    def error_received(self, exc: Any) -> None:
        pass


class SubprocessProtocol(BaseProtocol):
    def pipe_data_received(self, fd: Any, data: Any) -> None:
        pass

    def pipe_connection_lost(self, fd: Any, exc: Any) -> None:
        pass

    def process_exited(self) -> None:
        pass


class _ByteTransport(Transport):
    """Bytes over a file descriptor that does not block; the way they are read,
    sent and closed is the subclass's."""

    def __init__(self, loop: Any, fd: int, protocol: Any, extra: Any, server: Any, reads: bool) -> None:
        super().__init__(extra)
        self._loop: Any = loop
        self._fd = fd
        self._protocol: Any = protocol
        self._server: Any = server
        self._out: Any = bytearray()
        self._closing = False
        self._over = False
        self._eof = False
        self._reads = reads
        self._paused = False
        self._full = False
        self._high = 65536
        self._low = 16384
        if server is not None:
            server._attach(self)

    def _begin(self, waiter: Any) -> None:
        loop: Any = self._loop
        loop.call_soon(self._protocol.connection_made, self)
        loop.call_soon(self._listen)
        if waiter is not None:
            loop.call_soon(_set_unless_done, waiter, None)

    def _recv(self) -> Any:
        return os.read(self._fd, 262144)

    def _send(self, data: Any) -> int:
        return os.write(self._fd, data)

    def _shut(self) -> None:
        pass

    def _shut_fd(self) -> None:
        os.close(self._fd)

    def _listen(self) -> None:
        if self._reads and not self._closing and not self._paused:
            self._loop.add_reader(self._fd, self._on_read)

    def _on_read(self) -> None:
        if self._over:
            return
        try:
            data: Any = self._recv()
        except (BlockingIOError, InterruptedError):
            return
        except OSError as e:
            self._fatal(e, "Fatal read error on socket transport")
            return
        p: Any = self._protocol
        if data:
            if isinstance(p, BufferedProtocol):
                while data:
                    buf: Any = p.get_buffer(len(data))
                    n = min(len(buf), len(data))
                    buf[:n] = data[:n]
                    p.buffer_updated(n)
                    data = data[n:]
            else:
                p.data_received(data)
            return
        self._loop.remove_reader(self._fd)
        self._reads = False
        # a pipe has no other half to keep open
        if not p.eof_received() or isinstance(self, _PipeTransport):
            self.close()

    def _on_write(self) -> None:
        if self._over:
            return
        try:
            n = self._send(bytes(self._out[:262144]))
        except (BlockingIOError, InterruptedError):
            return
        except OSError as e:
            self._fatal(e, "Fatal write error on socket transport")
            return
        del self._out[:n]
        if self._full and len(self._out) <= self._low:
            self._full = False
            self._protocol.resume_writing()
        if not self._out:
            self._loop.remove_writer(self._fd)
            if self._closing:
                self._lost(None)
            elif self._eof:
                self._shut()

    def write(self, data: Any) -> None:
        if not isinstance(data, (bytes, bytearray, memoryview)):
            raise TypeError("data argument must be a bytes-like object, not %r" % (type(data).__name__,))
        if self._eof:
            raise RuntimeError("Cannot call write() after write_eof()")
        if not data or self._over:
            return
        rest: Any = bytes(data)
        if not self._out:
            try:
                n = self._send(rest)
            except (BlockingIOError, InterruptedError):
                n = 0
            except OSError as e:
                self._fatal(e, "Fatal write error on socket transport")
                return
            if n == len(rest):
                return
            rest = rest[n:]
            self._loop.add_writer(self._fd, self._on_write)
        self._out += rest
        if not self._full and len(self._out) > self._high:
            self._full = True
            self._protocol.pause_writing()

    def writelines(self, list_of_data: Any) -> None:
        self.write(b"".join(list_of_data))

    def can_write_eof(self) -> Any:
        return True

    def write_eof(self) -> None:
        if self._eof or self._closing:
            return
        self._eof = True
        if not self._out:
            self._shut()

    def set_write_buffer_limits(self, high: Any = None, low: Any = None) -> None:
        if high is None:
            high = 65536 if low is None else 4 * low
        if low is None:
            low = high // 4
        if not high >= low >= 0:
            raise ValueError("high (%r) must be >= low (%r) must be >= 0" % (high, low))
        self._high = high
        self._low = low
        if not self._full and len(self._out) > self._high:
            self._full = True
            self._protocol.pause_writing()

    def get_write_buffer_limits(self) -> Any:
        return (self._low, self._high)

    def get_write_buffer_size(self) -> Any:
        return len(self._out)

    def is_reading(self) -> Any:
        return not self._closing and not self._paused

    def pause_reading(self) -> None:
        if self._closing or self._paused:
            return
        self._paused = True
        self._loop.remove_reader(self._fd)

    def resume_reading(self) -> None:
        if self._closing or not self._paused:
            return
        self._paused = False
        self._listen()

    def set_protocol(self, protocol: Any) -> None:
        self._protocol = protocol

    def get_protocol(self) -> Any:
        return self._protocol

    def is_closing(self) -> Any:
        return self._closing

    def close(self) -> None:
        if self._closing:
            return
        self._closing = True
        self._loop.remove_reader(self._fd)
        if not self._out:
            self._lost(None)

    def abort(self) -> None:
        self._lost(None)

    def _fatal(self, exc: Any, message: str) -> None:
        if not isinstance(exc, (BrokenPipeError, ConnectionResetError, ConnectionAbortedError)):
            self._loop.call_exception_handler({"message": message, "exception": exc, "transport": self,
                                               "protocol": self._protocol})
        self._lost(exc)

    def _lost(self, exc: Any) -> None:
        if self._over:
            return
        self._over = True
        self._closing = True
        self._out.clear()
        self._loop.remove_reader(self._fd)
        self._loop.remove_writer(self._fd)
        self._loop.call_soon(self._gone, exc)

    def _gone(self, exc: Any) -> None:
        try:
            self._protocol.connection_lost(exc)
        finally:
            # the protocol has this transport, and nothing else ends that circle
            self._protocol = None
            self._shut_fd()
            if self._server is not None:
                self._server._detach(self)
                self._server = None


class _SocketTransport(_ByteTransport):
    def __init__(self, loop: Any, sock: Any, protocol: Any, server: Any = None) -> None:
        extra: Any = {"socket": sock}
        try:
            extra["sockname"] = sock.getsockname()
        except OSError:
            extra["sockname"] = None
        try:
            extra["peername"] = sock.getpeername()
        except OSError:
            extra["peername"] = None
        self._sock: Any = sock
        super().__init__(loop, sock.fileno(), protocol, extra, server, True)

    def _recv(self) -> Any:
        return self._sock.recv(262144)

    def _send(self, data: Any) -> int:
        return self._sock.send(data)

    def _shut(self) -> None:
        try:
            self._sock.shutdown(socket.SHUT_WR)
        except OSError:
            pass

    def _shut_fd(self) -> None:
        self._sock.close()


class _PipeTransport(_ByteTransport):
    def __init__(self, loop: Any, pipe: Any, protocol: Any, reads: bool) -> None:
        self._pipe: Any = pipe
        super().__init__(loop, pipe.fileno(), protocol, {"pipe": pipe}, None, reads)
        os.set_blocking(self._fd, False)

    def _shut(self) -> None:
        self.close()

    def _shut_fd(self) -> None:
        self._pipe.close()


class _DatagramTransport(DatagramTransport):
    def __init__(self, loop: Any, sock: Any, protocol: Any, address: Any) -> None:
        extra: Any = {"socket": sock, "sockname": sock.getsockname(), "peername": address}
        super().__init__(extra)
        self._loop: Any = loop
        self._sock: Any = sock
        self._protocol: Any = protocol
        self._address: Any = address
        self._out: Any = deque()
        self._closing = False
        self._over = False

    def _begin(self, waiter: Any) -> None:
        self._loop.call_soon(self._protocol.connection_made, self)
        self._loop.call_soon(self._listen)
        self._loop.call_soon(_set_unless_done, waiter, None)

    def _listen(self) -> None:
        if not self._closing:
            self._loop.add_reader(self._sock.fileno(), self._on_read)

    def _on_read(self) -> None:
        if self._over:
            return
        try:
            data, addr = self._sock.recvfrom(262144)
        except (BlockingIOError, InterruptedError):
            return
        except OSError as e:
            self._protocol.error_received(e)
            return
        self._protocol.datagram_received(data, addr)

    def _put(self, data: Any, addr: Any) -> bool:
        try:
            if self._address is not None:
                self._sock.send(data)
            else:
                self._sock.sendto(data, addr)
        except (BlockingIOError, InterruptedError):
            return False
        except OSError as e:
            self._protocol.error_received(e)
        return True

    def sendto(self, data: Any, addr: Any = None) -> None:
        if not isinstance(data, (bytes, bytearray, memoryview)):
            raise TypeError("data argument must be a bytes-like object, not %r" % (type(data).__name__,))
        if self._address is not None and addr is not None and addr != self._address:
            raise ValueError("Invalid address: must be None or %s" % (self._address,))
        if self._over:
            return
        if not self._out:
            if self._put(bytes(data), addr):
                return
            self._loop.add_writer(self._sock.fileno(), self._on_write)
        self._out.append((bytes(data), addr))

    def _on_write(self) -> None:
        while self._out:
            data, addr = self._out[0]
            if not self._put(data, addr):
                return
            self._out.popleft()
        self._loop.remove_writer(self._sock.fileno())
        if self._closing:
            self._lost()

    def set_protocol(self, protocol: Any) -> None:
        self._protocol = protocol

    def get_protocol(self) -> Any:
        return self._protocol

    def is_closing(self) -> Any:
        return self._closing

    def close(self) -> None:
        if self._closing:
            return
        self._closing = True
        self._loop.remove_reader(self._sock.fileno())
        if not self._out:
            self._lost()

    def abort(self) -> None:
        self._lost()

    def _lost(self) -> None:
        if self._over:
            return
        self._over = True
        self._closing = True
        self._out.clear()
        self._loop.remove_reader(self._sock.fileno())
        self._loop.remove_writer(self._sock.fileno())
        self._loop.call_soon(self._gone)

    def _gone(self) -> None:
        p: Any = self._protocol
        self._protocol = None
        p.connection_lost(None)
        self._sock.close()


class AbstractServer:
    """A server that listens."""


class Server(AbstractServer):
    def __init__(self, loop: Any, sockets: Any, factory: Any, backlog: int) -> None:
        self._loop: Any = loop
        self._sockets: Any = sockets
        self._factory: Any = factory
        self._backlog = backlog
        self._serving = False
        self._clients: Any = {}
        self._waiters: Any = []
        self._forever: Any = None

    def __repr__(self) -> str:
        return "<Server sockets=%r>" % (self.sockets,)

    def _attach(self, transport: Any) -> None:
        self._clients[id(transport)] = transport

    def _detach(self, transport: Any) -> None:
        self._clients.pop(id(transport), None)
        if not self._clients and self._sockets is None:
            self._wake()

    def _wake(self) -> None:
        w: Any = self._waiters
        self._waiters = None
        if w is not None:
            for f in w:
                _set_unless_done(f, None)

    def get_loop(self) -> Any:
        return self._loop

    def is_serving(self) -> bool:
        return self._serving

    @property
    def sockets(self) -> Any:
        if self._sockets is None:
            return ()
        return tuple(self._sockets)

    def _start(self) -> None:
        if self._serving:
            return
        self._serving = True
        for s in self._sockets:
            s.listen(self._backlog)
            self._loop.add_reader(s.fileno(), self._accept, s)

    def _accept(self, sock: Any) -> None:
        for i in range(self._backlog + 1):
            if self._sockets is None:
                return
            try:
                conn, addr = sock.accept()
            except (BlockingIOError, InterruptedError, ConnectionAbortedError):
                return
            conn.setblocking(False)
            t: Any = _SocketTransport(self._loop, conn, self._factory(), self)
            t._begin(None)

    async def start_serving(self) -> None:
        self._start()
        await sleep(0)

    async def serve_forever(self) -> None:
        if self._forever is not None:
            raise RuntimeError("server %r is already being awaited on serve_forever()" % (self,))
        if self._sockets is None:
            raise RuntimeError("server %r is closed" % (self,))
        self._start()
        self._forever = self._loop.create_future()
        try:
            await self._forever
        except CancelledError:
            try:
                self.close()
                await self.wait_closed()
            finally:
                raise
        finally:
            self._forever = None

    def close(self) -> None:
        socks: Any = self._sockets
        if socks is None:
            return
        self._sockets = None
        for s in socks:
            self._loop.remove_reader(s.fileno())
            s.close()
        self._serving = False
        if self._forever is not None and not self._forever.done():
            self._forever.cancel()
            self._forever = None
        if not self._clients:
            self._wake()

    def close_clients(self) -> None:
        for t in list(self._clients.values()):
            t.close()

    def abort_clients(self) -> None:
        for t in list(self._clients.values()):
            t.abort()

    async def wait_closed(self) -> None:
        if self._waiters is None:
            return
        f: Any = self._loop.create_future()
        self._waiters.append(f)
        await f

    async def __aenter__(self) -> Any:
        return self

    async def __aexit__(self, *exc: Any) -> None:
        self.close()
        await self.wait_closed()


_tls: Any = None        # the protocol of _pxxaiotls, when the program has it


def _use_tls(cls: Any) -> None:
    global _tls
    _tls = cls


def _no_tls(ssl: Any) -> None:
    if ssl:
        raise NotImplementedError("asyncio: the server's side of TLS")


def _tls_wanted(ssl: Any, handshake_timeout: Any, shutdown_timeout: Any) -> None:
    if not ssl:
        if handshake_timeout is not None:
            raise ValueError("ssl_handshake_timeout is only meaningful with ssl")
        if shutdown_timeout is not None:
            raise ValueError("ssl_shutdown_timeout is only meaningful with ssl")
    elif _tls is None:
        raise NotImplementedError("asyncio: ssl= in a program that does not import ssl")


async def _addresses(loop: Any, host: Any, port: Any, family: int, kind: int, proto: int, flags: int) -> Any:
    numeric = host is None or host == "localhost"
    if not numeric:
        try:
            socket.inet_pton(socket.AF_INET6 if ":" in host else socket.AF_INET, host)
            numeric = True
        except (OSError, ValueError):
            pass
    if numeric:
        r: Any = socket.getaddrinfo(host, port, family, kind, proto, flags)
    else:
        r = await loop.run_in_executor(None, socket.getaddrinfo, host, port, family, kind, proto, flags)
    if not r:
        raise OSError("getaddrinfo() returned empty list")
    return r


async def _connect(loop: Any, sock: Any, address: Any) -> None:
    fd = sock.fileno()
    try:
        sock.connect(address)
        return
    except (BlockingIOError, InterruptedError):
        pass
    f: Any = loop.create_future()
    loop.add_writer(fd, _set_unless_done, f, None)
    try:
        await f
    finally:
        loop.remove_writer(fd)
    e = sock.getsockopt(socket.SOL_SOCKET, socket.SO_ERROR)
    if e != 0:
        raise OSError(e, "Connect call failed %s" % (address,))


async def _open(loop: Any, infos: Any, local: Any) -> Any:
    errors: Any = []
    for fam, kind, proto, name, address in infos:
        sock: Any = socket.socket(fam, kind, proto)
        try:
            sock.setblocking(False)
            if local is not None:
                sock.bind(local)
            await _connect(loop, sock, address)
            return sock
        except OSError as e:
            sock.close()
            errors.append(e)
        except BaseException:
            sock.close()
            raise
    if len(errors) == 1 or all(str(e) == str(errors[0]) for e in errors):
        raise errors[0]
    raise OSError("Multiple exceptions: " + ", ".join(str(e) for e in errors))


class _UnixSelectorEventLoop(BaseEventLoop):
    """The loop's calls for sockets, pipes and processes."""

    async def getaddrinfo(self, host: Any, port: Any, *, family: int = 0, type: int = 0, proto: int = 0,
                          flags: int = 0) -> Any:
        return await _addresses(self, host, port, family, type, proto, flags)

    async def getnameinfo(self, sockaddr: Any, flags: int = 0) -> Any:
        return await self.run_in_executor(None, socket.getnameinfo, sockaddr, flags)

    async def create_connection(self, protocol_factory: Any, host: Any = None, port: Any = None, *, ssl: Any = None,
                                family: int = 0, proto: int = 0, flags: int = 0, sock: Any = None,
                                local_addr: Any = None, server_hostname: Any = None, ssl_handshake_timeout: Any = None,
                                ssl_shutdown_timeout: Any = None, happy_eyeballs_delay: Any = None,
                                interleave: Any = None, all_errors: bool = False) -> Any:
        if server_hostname is not None and not ssl:
            raise ValueError("server_hostname is only meaningful with ssl")
        if server_hostname is None and ssl:
            if not host:
                raise ValueError("You must set server_hostname when using ssl without a host")
            server_hostname = host
        _tls_wanted(ssl, ssl_handshake_timeout, ssl_shutdown_timeout)
        if host is not None or port is not None:
            if sock is not None:
                raise ValueError("host/port and sock can not be specified at the same time")
            infos: Any = await _addresses(self, host, port, family, socket.SOCK_STREAM, proto, flags)
            sock = await _open(self, infos, local_addr)
        elif sock is None:
            raise ValueError("host and port was not specified and no sock specified")
        return await self._client(protocol_factory, sock, ssl, server_hostname, ssl_handshake_timeout,
                                  ssl_shutdown_timeout)

    async def create_unix_connection(self, protocol_factory: Any, path: Any = None, *, ssl: Any = None, sock: Any = None,
                                     server_hostname: Any = None, ssl_handshake_timeout: Any = None,
                                     ssl_shutdown_timeout: Any = None) -> Any:
        if server_hostname is not None and not ssl:
            raise ValueError("server_hostname is only meaningful with ssl")
        if server_hostname is None and ssl:
            raise ValueError("you have to pass server_hostname when using ssl")
        _tls_wanted(ssl, ssl_handshake_timeout, ssl_shutdown_timeout)
        if path is not None:
            if sock is not None:
                raise ValueError("path and sock can not be specified at the same time")
            sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM, 0)
            try:
                sock.setblocking(False)
                await _connect(self, sock, os.fspath(path))
            except BaseException:
                sock.close()
                raise
        elif sock is None:
            raise ValueError("no path and sock were specified")
        return await self._client(protocol_factory, sock, ssl, server_hostname, ssl_handshake_timeout,
                                  ssl_shutdown_timeout)

    async def connect_accepted_socket(self, protocol_factory: Any, sock: Any, *, ssl: Any = None,
                                      ssl_handshake_timeout: Any = None, ssl_shutdown_timeout: Any = None) -> Any:
        _no_tls(ssl)
        return await self._client(protocol_factory, sock)

    async def _client(self, factory: Any, sock: Any, ssl: Any = None, host: Any = None, start: Any = None,
                      end: Any = None) -> Any:
        sock.setblocking(False)
        p: Any = factory()
        f: Any = self.create_future()
        if ssl:
            try:
                q: Any = _tls(self, p, ssl, host, f, start, end, True)
            except BaseException:
                sock.close()
                raise
            low: Any = _SocketTransport(self, sock, q)
            low._begin(None)
            try:
                t: Any = await f
            except BaseException:
                low.abort()
                raise
            return t, p
        t = _SocketTransport(self, sock, p)
        t._begin(f)
        try:
            await f
        except BaseException:
            t.close()
            raise
        return t, p

    async def start_tls(self, transport: Any, protocol: Any, sslcontext: Any, *, server_side: bool = False,
                        server_hostname: Any = None, ssl_handshake_timeout: Any = None,
                        ssl_shutdown_timeout: Any = None) -> Any:
        _no_tls(server_side)
        _tls_wanted(True, None, None)
        f: Any = self.create_future()
        q: Any = _tls(self, protocol, sslcontext, server_hostname, f, ssl_handshake_timeout, ssl_shutdown_timeout, False)
        # nothing may arrive between the two protocols
        transport.pause_reading()
        transport.set_protocol(q)
        self.call_soon(q.connection_made, transport)
        self.call_soon(transport.resume_reading)
        try:
            t: Any = await f
        except BaseException:
            transport.close()
            raise
        return t

    async def create_server(self, protocol_factory: Any, host: Any = None, port: Any = None, *, family: int = 0,
                            flags: int = 1, sock: Any = None, backlog: int = 100, ssl: Any = None,
                            reuse_address: Any = None, reuse_port: Any = None, keep_alive: Any = None,
                            ssl_handshake_timeout: Any = None, ssl_shutdown_timeout: Any = None,
                            start_serving: bool = True) -> Any:
        _no_tls(ssl)
        socks: Any = []
        if host is not None or port is not None:
            if sock is not None:
                raise ValueError("host/port and sock can not be specified at the same time")
            hosts: Any = [host]
            if host == "":
                hosts = [None]
            elif host is not None and not isinstance(host, str):
                hosts = list(host)
            seen: Any = []
            for h in hosts:
                for info in await _addresses(self, h, port, family, socket.SOCK_STREAM, 0, flags):
                    if info not in seen:
                        seen.append(info)
            done = False
            try:
                for fam, kind, proto, name, address in seen:
                    s: Any = socket.socket(fam, kind, proto)
                    socks.append(s)
                    if reuse_address is None or reuse_address:
                        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                    if reuse_port:
                        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
                    if keep_alive:
                        s.setsockopt(socket.SOL_SOCKET, socket.SO_KEEPALIVE, 1)
                    if fam == socket.AF_INET6:
                        s.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 1)
                    try:
                        s.bind(address)
                    except OSError as e:
                        raise OSError(e.errno, "error while attempting to bind on address %r: %s"
                                      % (address, str(e).lower()))
                done = True
            finally:
                if not done:
                    for s in socks:
                        s.close()
        elif sock is None:
            raise ValueError("Neither host/port nor sock were specified")
        else:
            socks.append(sock)
        return await self._serve(protocol_factory, socks, backlog, start_serving)

    async def create_unix_server(self, protocol_factory: Any, path: Any = None, *, sock: Any = None, backlog: int = 100,
                                 ssl: Any = None, ssl_handshake_timeout: Any = None, ssl_shutdown_timeout: Any = None,
                                 start_serving: bool = True, cleanup_socket: bool = True) -> Any:
        _no_tls(ssl)
        if path is not None:
            if sock is not None:
                raise ValueError("path and sock can not be specified at the same time")
            path = os.fspath(path)
            sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                if os.path.exists(path):
                    os.remove(path)
                sock.bind(path)
            except BaseException:
                sock.close()
                raise
        elif sock is None:
            raise ValueError("path was not specified, and no sock specified")
        return await self._serve(protocol_factory, [sock], backlog, start_serving)

    async def _serve(self, factory: Any, socks: Any, backlog: int, start: bool) -> Any:
        for s in socks:
            s.setblocking(False)
        r: Any = Server(self, socks, factory, backlog)
        if start:
            r._start()
            await sleep(0)
        return r

    async def create_datagram_endpoint(self, protocol_factory: Any, local_addr: Any = None, remote_addr: Any = None, *,
                                       family: int = 0, proto: int = 0, flags: int = 0, reuse_port: Any = None,
                                       allow_broadcast: Any = None, sock: Any = None) -> Any:
        address: Any = None
        if sock is None:
            if local_addr is None and remote_addr is None and family == 0:
                raise ValueError("unexpected address family")
            there: Any = None
            here: Any = None
            if remote_addr is not None:
                there = (await _addresses(self, remote_addr[0], remote_addr[1], family, socket.SOCK_DGRAM, proto, flags))[0]
                family = there[0]
            if local_addr is not None:
                here = (await _addresses(self, local_addr[0], local_addr[1], family, socket.SOCK_DGRAM, proto, flags))[0]
                family = here[0]
            sock = socket.socket(family, socket.SOCK_DGRAM, proto)
            try:
                if reuse_port:
                    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
                if allow_broadcast:
                    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
                sock.setblocking(False)
                if here is not None:
                    sock.bind(here[4])
                if there is not None:
                    address = there[4]
                    sock.connect(address)
            except BaseException:
                sock.close()
                raise
        else:
            sock.setblocking(False)
        p: Any = protocol_factory()
        t: Any = _DatagramTransport(self, sock, p, address)
        f: Any = self.create_future()
        t._begin(f)
        await f
        return t, p

    async def connect_read_pipe(self, protocol_factory: Any, pipe: Any) -> Any:
        return await self._piped(protocol_factory, pipe, True)

    async def connect_write_pipe(self, protocol_factory: Any, pipe: Any) -> Any:
        return await self._piped(protocol_factory, pipe, False)

    async def subprocess_exec(self, protocol_factory: Any, program: Any, *args: Any, stdin: Any = _sub.PIPE,
                              stdout: Any = _sub.PIPE, stderr: Any = _sub.PIPE, universal_newlines: Any = False,
                              shell: Any = False, bufsize: Any = 0, encoding: Any = None, errors: Any = None,
                              text: Any = None, **kwargs: Any) -> Any:
        if shell:
            raise ValueError("shell must be False")
        _only_bytes(universal_newlines, bufsize, text, encoding, errors)
        return await self._process(protocol_factory, [program] + list(args), False, stdin, stdout, stderr, kwargs)

    async def subprocess_shell(self, protocol_factory: Any, cmd: Any, *, stdin: Any = _sub.PIPE,
                               stdout: Any = _sub.PIPE, stderr: Any = _sub.PIPE, universal_newlines: Any = False,
                               shell: Any = True, bufsize: Any = 0, encoding: Any = None, errors: Any = None,
                               text: Any = None, **kwargs: Any) -> Any:
        if not isinstance(cmd, (bytes, str)):
            raise ValueError("cmd must be a string")
        if not shell:
            raise ValueError("shell must be True")
        _only_bytes(universal_newlines, bufsize, text, encoding, errors)
        return await self._process(protocol_factory, cmd, True, stdin, stdout, stderr, kwargs)

    async def _process(self, factory: Any, args: Any, shell: bool, stdin: Any, stdout: Any, stderr: Any,
                       kwds: Any) -> Any:
        p: Any = factory()
        t: Any = _ProcessTransport(self, p, _sub.Popen(args, shell=shell, stdin=stdin, stdout=stdout, stderr=stderr,
                                                       bufsize=0, **kwds))
        await t._open()
        return t, p

    async def _piped(self, factory: Any, pipe: Any, reads: bool) -> Any:
        p: Any = factory()
        t: Any = _PipeTransport(self, pipe, p, reads)
        f: Any = self.create_future()
        t._begin(f)
        await f
        return t, p

    # -- a socket of the program's own

    async def _ready_for(self, sock: Any, writes: bool) -> None:
        f: Any = self.create_future()
        fd = sock.fileno()
        if writes:
            self.add_writer(fd, _set_unless_done, f, None)
        else:
            self.add_reader(fd, _set_unless_done, f, None)
        try:
            await f
        finally:
            if writes:
                self.remove_writer(fd)
            else:
                self.remove_reader(fd)

    async def sock_recv(self, sock: Any, n: int) -> Any:
        while True:
            try:
                return sock.recv(n)
            except (BlockingIOError, InterruptedError):
                pass
            await self._ready_for(sock, False)

    async def sock_recvfrom(self, sock: Any, bufsize: int) -> Any:
        while True:
            try:
                return sock.recvfrom(bufsize)
            except (BlockingIOError, InterruptedError):
                pass
            await self._ready_for(sock, False)

    async def sock_sendall(self, sock: Any, data: Any) -> None:
        rest: Any = bytes(data)
        while rest:
            try:
                n = sock.send(rest)
                rest = rest[n:]
                continue
            except (BlockingIOError, InterruptedError):
                pass
            await self._ready_for(sock, True)

    async def sock_sendto(self, sock: Any, data: Any, address: Any) -> Any:
        while True:
            try:
                return sock.sendto(data, address)
            except (BlockingIOError, InterruptedError):
                pass
            await self._ready_for(sock, True)

    async def sock_connect(self, sock: Any, address: Any) -> None:
        if sock.family != socket.AF_UNIX:
            infos: Any = await _addresses(self, address[0], address[1], sock.family, sock.type, sock.proto, 0)
            address = infos[0][4]
        await _connect(self, sock, address)

    async def sock_accept(self, sock: Any) -> Any:
        while True:
            try:
                conn, addr = sock.accept()
                conn.setblocking(False)
                return conn, addr
            except (BlockingIOError, InterruptedError):
                pass
            await self._ready_for(sock, False)

    # -- signals

    def add_signal_handler(self, sig: Any, callback: Any, *args: Any) -> None:
        import signal
        if iscoroutine(callback) or iscoroutinefunction(callback):
            raise TypeError("coroutines cannot be used with add_signal_handler()")
        self._check_closed()
        h: Any = Handle(callback, args, self)

        def caught(number: Any, frame: Any) -> None:
            if not h._cancelled:
                self.call_soon_threadsafe(h._run)

        self._signals[int(sig)] = h
        signal.signal(sig, caught)

    def remove_signal_handler(self, sig: Any) -> bool:
        import signal
        if self._signals.pop(int(sig), None) is None:
            return False
        signal.signal(sig, signal.default_int_handler if sig == signal.SIGINT else signal.SIG_DFL)
        return True


# ---- streams ---------------------------------------------------------------

_LIMIT = 65536


class FlowControlMixin:
    _paused = False
    _gone = False

    def pause_writing(self) -> None:
        self._paused = True

    def resume_writing(self) -> None:
        self._paused = False
        self._drained(None)

    def _drained(self, exc: Any) -> None:
        w: Any = self._drains
        self._drains = []
        for f in w:
            if f.done():
                continue
            if exc is None:
                f.set_result(None)
            else:
                f.set_exception(exc)

    async def _drain(self) -> None:
        if self._gone:
            raise ConnectionResetError("Connection lost")
        if not self._paused:
            return
        f: Any = self._loop.create_future()
        self._drains.append(f)
        await f


class StreamReaderProtocol(FlowControlMixin, Protocol):
    def __init__(self, stream_reader: Any, client_connected_cb: Any = None, loop: Any = None) -> None:
        self._loop: Any = get_event_loop() if loop is None else loop
        self._reader: Any = stream_reader
        self._cb: Any = client_connected_cb
        self._task: Any = None
        self._transport: Any = None
        self._paused = False
        self._gone = False
        self._drains: Any = []
        self._closed: Any = self._loop.create_future()

    def connection_made(self, transport: Any) -> None:
        self._transport = transport
        r: Any = self._reader
        if r is not None:
            r.set_transport(transport)
        if self._cb is None:
            return
        w: Any = StreamWriter(transport, self, r, self._loop)
        res: Any = self._cb(r, w)
        if iscoroutine(res):
            self._task = self._loop.create_task(res)
            self._task.add_done_callback(self._served)

    def _served(self, task: Any) -> None:
        self._task = None
        if task.cancelled():
            self._transport.close()
            return
        e: Any = task.exception()
        if e is not None:
            self._loop.call_exception_handler({"message": "Unhandled exception in client_connected_cb", "exception": e,
                                               "transport": self._transport})
            self._transport.close()

    def connection_lost(self, exc: Any) -> None:
        self._gone = True
        r: Any = self._reader
        self._reader = None
        self._transport = None
        if r is not None:
            if exc is None:
                r.feed_eof()
            else:
                r.set_exception(exc)
        if not self._closed.done():
            if exc is None:
                self._closed.set_result(None)
            else:
                self._closed.set_exception(exc)
                self._closed.exception()
        self._drained(exc)

    def data_received(self, data: Any) -> None:
        if self._reader is not None:
            self._reader.feed_data(data)

    def eof_received(self) -> Any:
        if self._reader is not None:
            self._reader.feed_eof()
        return True


class StreamWriter:
    def __init__(self, transport: Any, protocol: Any, reader: Any, loop: Any) -> None:
        self._transport: Any = transport
        self._protocol: Any = protocol
        self._reader: Any = reader
        self._loop: Any = loop

    @property
    def transport(self) -> Any:
        return self._transport

    def write(self, data: Any) -> None:
        self._transport.write(data)

    def writelines(self, data: Any) -> None:
        self._transport.writelines(data)

    def write_eof(self) -> None:
        self._transport.write_eof()

    def can_write_eof(self) -> Any:
        return self._transport.can_write_eof()

    def close(self) -> None:
        self._transport.close()

    def is_closing(self) -> Any:
        return self._transport.is_closing()

    async def wait_closed(self) -> None:
        await shield(self._protocol._closed)

    def get_extra_info(self, name: Any, default: Any = None) -> Any:
        return self._transport.get_extra_info(name, default)

    async def drain(self) -> None:
        if self._reader is not None:
            e: Any = self._reader.exception()
            if e is not None:
                raise e
        if self._transport.is_closing():
            await sleep(0)
        await self._protocol._drain()

    async def start_tls(self, sslcontext: Any, *, server_hostname: Any = None, ssl_handshake_timeout: Any = None,
                        ssl_shutdown_timeout: Any = None) -> None:
        p: Any = self._protocol
        await self.drain()
        r: Any = self._reader
        if r is not None and len(r._buffer) > 0:
            # sent before the encryption began, by the peer or by anyone between:
            # it must not be read as if it had come over TLS
            raise ConnectionError("data arrived before start_tls")
        t: Any = await self._loop.start_tls(self._transport, p, sslcontext, server_side=p._cb is not None,
                                            server_hostname=server_hostname,
                                            ssl_handshake_timeout=ssl_handshake_timeout,
                                            ssl_shutdown_timeout=ssl_shutdown_timeout)
        self._transport = t
        p._transport = t
        if r is not None:
            r._transport = t


class StreamReader:
    def __init__(self, limit: Any = _LIMIT, loop: Any = None) -> None:
        if limit <= 0:
            raise ValueError("Limit cannot be <= 0")
        self._limit = limit
        self._loop: Any = get_event_loop() if loop is None else loop
        self._buffer: Any = bytearray()
        self._eof = False
        self._waiter: Any = None
        self._exception: Any = None
        self._transport: Any = None
        self._paused = False

    def exception(self) -> Any:
        return self._exception

    def set_exception(self, exc: Any) -> None:
        self._exception = exc
        w: Any = self._waiter
        if w is not None:
            self._waiter = None
            if not w.cancelled():
                w.set_exception(exc)

    def _wake(self) -> None:
        w: Any = self._waiter
        if w is not None:
            self._waiter = None
            _set_unless_done(w, None)

    def set_transport(self, transport: Any) -> None:
        self._transport = transport

    def _resume(self) -> None:
        if self._paused and len(self._buffer) <= self._limit:
            self._paused = False
            self._transport.resume_reading()

    def feed_eof(self) -> None:
        self._eof = True
        self._wake()

    def at_eof(self) -> bool:
        return self._eof and not self._buffer

    def feed_data(self, data: Any) -> None:
        if not data:
            return
        self._buffer += data
        self._wake()
        if self._transport is not None and not self._paused and len(self._buffer) > 2 * self._limit:
            self._transport.pause_reading()
            self._paused = True

    async def _wait(self, name: str) -> None:
        if self._waiter is not None:
            raise RuntimeError("%s() called while another coroutine is already waiting for incoming data" % name)
        if self._paused:
            self._paused = False
            self._transport.resume_reading()
        self._waiter = self._loop.create_future()
        try:
            await self._waiter
        finally:
            self._waiter = None

    def _take(self, n: int) -> Any:
        r: Any = bytes(self._buffer[:n])
        del self._buffer[:n]
        self._resume()
        return r

    async def readline(self) -> Any:
        try:
            return await self.readuntil(b"\n")
        except IncompleteReadError as e:
            return e.partial
        except LimitOverrunError as e:
            if self._buffer.startswith(b"\n", e.consumed):
                del self._buffer[:e.consumed + 1]
            else:
                self._buffer.clear()
            self._resume()
            raise ValueError(e.args[0])

    async def readuntil(self, separator: Any = b"\n") -> Any:
        seps: Any = [separator]
        if isinstance(separator, tuple):
            seps = sorted(separator, key=len)
        if not seps:
            raise ValueError("Separator should contain at least one element")
        least = len(seps[0])
        most = len(seps[-1])
        if least == 0:
            raise ValueError("Separator should be at least one-byte string")
        if self._exception is not None:
            raise self._exception
        start = 0
        while True:
            have = len(self._buffer)
            if have - start >= least:
                at = -1
                end = -1
                for s in seps:
                    k = self._buffer.find(s, start)
                    if k >= 0 and (end < 0 or k + len(s) < end):
                        at = k
                        end = k + len(s)
                if end >= 0:
                    if at > self._limit:
                        raise LimitOverrunError("Separator is found, but chunk is longer than limit", at)
                    return self._take(end)
                start = max(0, have + 1 - most)
                if start > self._limit:
                    raise LimitOverrunError("Separator is not found, and chunk exceed the limit", start)
            if self._eof:
                part: Any = bytes(self._buffer)
                self._buffer.clear()
                raise IncompleteReadError(part, None)
            await self._wait("readuntil")

    async def read(self, n: int = -1) -> Any:
        if self._exception is not None:
            raise self._exception
        if n == 0:
            return b""
        if n < 0:
            parts: Any = []
            while True:
                b: Any = await self.read(self._limit)
                if not b:
                    break
                parts.append(b)
            return b"".join(parts)
        if not self._buffer and not self._eof:
            await self._wait("read")
        return self._take(n)

    async def readexactly(self, n: int) -> Any:
        if n < 0:
            raise ValueError("readexactly size can not be less than zero")
        if self._exception is not None:
            raise self._exception
        if n == 0:
            return b""
        while len(self._buffer) < n:
            if self._eof:
                part: Any = bytes(self._buffer)
                self._buffer.clear()
                raise IncompleteReadError(part, n)
            await self._wait("readexactly")
        return self._take(n)

    def __aiter__(self) -> Any:
        return self

    async def __anext__(self) -> Any:
        r: Any = await self.readline()
        if r == b"":
            raise StopAsyncIteration
        return r


async def open_connection(host: Any = None, port: Any = None, *, limit: Any = _LIMIT, **kwds: Any) -> Any:
    loop: Any = get_running_loop()
    r: Any = StreamReader(limit, loop)
    p: Any = StreamReaderProtocol(r, None, loop)
    t, q = await loop.create_connection(lambda: p, host, port, **kwds)
    return r, StreamWriter(t, p, r, loop)


async def start_server(client_connected_cb: Any, host: Any = None, port: Any = None, *, limit: Any = _LIMIT,
                       **kwds: Any) -> Any:
    loop: Any = get_running_loop()

    def factory() -> Any:
        return StreamReaderProtocol(StreamReader(limit, loop), client_connected_cb, loop)

    return await loop.create_server(factory, host, port, **kwds)


async def open_unix_connection(path: Any = None, *, limit: Any = _LIMIT, **kwds: Any) -> Any:
    loop: Any = get_running_loop()
    r: Any = StreamReader(limit, loop)
    p: Any = StreamReaderProtocol(r, None, loop)
    t, q = await loop.create_unix_connection(lambda: p, path, **kwds)
    return r, StreamWriter(t, p, r, loop)


async def start_unix_server(client_connected_cb: Any, path: Any = None, *, limit: Any = _LIMIT, **kwds: Any) -> Any:
    loop: Any = get_running_loop()

    def factory() -> Any:
        return StreamReaderProtocol(StreamReader(limit, loop), client_connected_cb, loop)

    return await loop.create_unix_server(factory, path, **kwds)


# ---- processes -------------------------------------------------------------

def _only_bytes(universal_newlines: Any, bufsize: Any, text: Any, encoding: Any, errors: Any) -> None:
    if universal_newlines:
        raise ValueError("universal_newlines must be False")
    if bufsize != 0:
        raise ValueError("bufsize must be 0")
    if text:
        raise ValueError("text must be False")
    if encoding is not None:
        raise ValueError("encoding must be None")
    if errors is not None:
        raise ValueError("errors must be None")


class _PipeEnd(Protocol):
    """The protocol of one pipe of a process: it tells the process's transport."""

    def __init__(self, owner: Any, fd: int) -> None:
        self._owner: Any = owner
        self._fd = fd

    def data_received(self, data: Any) -> None:
        self._owner._tell("pipe_data_received", self._fd, data)

    def connection_lost(self, exc: Any) -> None:
        o: Any = self._owner
        self._owner = None
        o._pipe_over(self._fd, exc)

    def pause_writing(self) -> None:
        self._owner._protocol.pause_writing()

    def resume_writing(self) -> None:
        self._owner._protocol.resume_writing()


class _ProcessTransport(SubprocessTransport):
    def __init__(self, loop: Any, protocol: Any, popen: Any) -> None:
        super().__init__({"subprocess": popen})
        self._loop: Any = loop
        self._protocol: Any = protocol
        self._popen: Any = popen
        self._pid: Any = popen.pid
        self._code: Any = None
        self._pipes: Any = {}
        self._left = 0          # pipes that are still open
        self._held: Any = []    # what happened before connection_made()
        self._waiters: Any = []
        self._closing = False
        self._ended = False

    def __repr__(self) -> str:
        return "<_UnixSubprocessTransport%s pid=%s %s>" % (
            " closed" if self._closing else "", self._pid,
            "running" if self._code is None else "returncode=%s" % (self._code,))

    async def _open(self) -> None:
        loop: Any = self._loop
        popen: Any = self._popen
        try:
            for fd, pipe in ((0, popen.stdin), (1, popen.stdout), (2, popen.stderr)):
                if pipe is None:
                    continue
                end: Any = _PipeEnd(self, fd)
                self._left += 1
                t, q = await loop._piped(lambda: end, pipe, fd != 0)
                self._pipes[fd] = t
        except BaseException:
            self._held = None
            self.close()
            raise
        loop.call_soon(self._protocol.connection_made, self)
        held: Any = self._held
        self._held = None
        for name, args in held:
            self._tell(name, *args)
        loop.call_later(0.001, self._look, 0.001)
        f: Any = loop.create_future()
        loop.call_soon(_set_unless_done, f, None)
        await f

    def _tell(self, name: str, *args: Any) -> None:
        if self._held is not None:
            self._held.append((name, args))
        elif self._protocol is not None:
            self._loop.call_soon(getattr(self._protocol, name), *args)

    def _pipe_over(self, fd: int, exc: Any) -> None:
        self._left -= 1
        self._tell("pipe_connection_lost", fd, exc)
        self._try_end()

    def _look(self, pause: float) -> None:
        code: Any = self._popen.poll()
        if code is None:
            self._loop.call_later(pause, self._look, min(pause * 1.5, 0.05))
            return
        self._code = code
        self._tell("process_exited")
        self._try_end()

    def _try_end(self) -> None:
        if self._code is not None and self._left == 0 and not self._ended:
            self._ended = True
            self._loop.call_soon(self._end)

    def _end(self) -> None:
        p: Any = self._protocol
        w: Any = self._waiters
        self._protocol = None
        self._popen = None
        self._waiters = []
        try:
            p.connection_lost(None)
        finally:
            for f in w:
                _set_unless_done(f, self._code)

    async def _wait(self) -> Any:
        if self._code is None:
            f: Any = self._loop.create_future()
            self._waiters.append(f)
            return await f
        return self._code

    def get_pid(self) -> Any:
        return self._pid

    def get_returncode(self) -> Any:
        return self._code

    def get_pipe_transport(self, fd: Any) -> Any:
        return self._pipes.get(fd)

    def set_protocol(self, protocol: Any) -> None:
        self._protocol = protocol

    def get_protocol(self) -> Any:
        return self._protocol

    def is_closing(self) -> Any:
        return self._closing

    def close(self) -> None:
        if self._closing:
            return
        self._closing = True
        for t in list(self._pipes.values()):
            t.close()
        if self._popen is not None and self._popen.poll() is None:
            self._popen.kill()

    def send_signal(self, signal: Any) -> None:
        if self._popen is None:
            raise ProcessLookupError()
        self._popen.send_signal(signal)

    def terminate(self) -> None:
        self.send_signal(15)

    def kill(self) -> None:
        self.send_signal(9)


class SubprocessStreamProtocol(FlowControlMixin, SubprocessProtocol):
    """The pipes of a process as streams."""

    def __init__(self, limit: Any, loop: Any) -> None:
        self._limit: Any = limit
        self._loop: Any = loop
        self._paused = False
        self._gone = False
        self._drains: Any = []
        self._closed: Any = loop.create_future()     # stdin's
        self._transport: Any = None
        self._reading = 0
        self._exited = False
        self.stdin: Any = None
        self.stdout: Any = None
        self.stderr: Any = None

    def _reader_of(self, t: Any) -> Any:
        if t is None:
            return None
        r: Any = StreamReader(self._limit, self._loop)
        r.set_transport(t)
        self._reading += 1
        return r

    def connection_made(self, transport: Any) -> None:
        self._transport = transport
        self.stdout = self._reader_of(transport.get_pipe_transport(1))
        self.stderr = self._reader_of(transport.get_pipe_transport(2))
        t: Any = transport.get_pipe_transport(0)
        if t is not None:
            self.stdin = StreamWriter(t, self, None, self._loop)

    def _stream(self, fd: Any) -> Any:
        return self.stdout if fd == 1 else self.stderr if fd == 2 else None

    def pipe_data_received(self, fd: Any, data: Any) -> None:
        r: Any = self._stream(fd)
        if r is not None:
            r.feed_data(data)

    def pipe_connection_lost(self, fd: Any, exc: Any) -> None:
        if fd == 0:
            self._gone = True
            self._drained(exc)
            if not self._closed.done():
                if exc is None:
                    self._closed.set_result(None)
                else:
                    self._closed.set_exception(exc)
                    self._closed.exception()
            return
        r: Any = self._stream(fd)
        if r is not None:
            self._reading -= 1
            if exc is None:
                r.feed_eof()
            else:
                r.set_exception(exc)
        self._perhaps_over()

    def process_exited(self) -> None:
        self._exited = True
        self._perhaps_over()

    def _perhaps_over(self) -> None:
        if self._exited and self._reading == 0 and self._transport is not None:
            t: Any = self._transport
            self._transport = None
            t.close()

    def connection_lost(self, exc: Any) -> None:
        self._gone = True
        self._drained(exc)
        # the writer knows this protocol: no circle is left behind
        self.stdin = None


class Process:
    """What create_subprocess_exec() gives."""

    def __init__(self, transport: Any, protocol: Any, loop: Any) -> None:
        self._transport: Any = transport
        self._protocol: Any = protocol
        self._loop: Any = loop
        self.stdin: Any = protocol.stdin
        self.stdout: Any = protocol.stdout
        self.stderr: Any = protocol.stderr
        self.pid: Any = transport.get_pid()

    def __repr__(self) -> str:
        return "<%s %s>" % (self.__class__.__name__, self.pid)

    @property
    def returncode(self) -> Any:
        return self._transport.get_returncode()

    async def wait(self) -> Any:
        return await self._transport._wait()

    def send_signal(self, signal: Any) -> None:
        self._transport.send_signal(signal)

    def terminate(self) -> None:
        self._transport.terminate()

    def kill(self) -> None:
        self._transport.kill()

    async def _feed(self, data: Any) -> None:
        try:
            if data is not None:
                self.stdin.write(data)
            await self.stdin.drain()
        except (BrokenPipeError, ConnectionResetError):
            pass
        self.stdin.close()

    async def _all_of(self, reader: Any) -> Any:
        if reader is None:
            return None
        return await reader.read()

    async def _nothing(self) -> None:
        return None

    async def communicate(self, input: Any = None) -> Any:
        feed: Any = self._nothing() if self.stdin is None else self._feed(input)
        a, out, err = await gather(feed, self._all_of(self.stdout), self._all_of(self.stderr))
        await self.wait()
        return out, err


async def create_subprocess_exec(program: Any, *args: Any, stdin: Any = None, stdout: Any = None, stderr: Any = None,
                                 limit: Any = _LIMIT, **kwds: Any) -> Any:
    loop: Any = get_running_loop()
    t, p = await loop.subprocess_exec(lambda: SubprocessStreamProtocol(limit, loop), program, *args, stdin=stdin,
                                      stdout=stdout, stderr=stderr, **kwds)
    return Process(t, p, loop)


async def create_subprocess_shell(cmd: Any, stdin: Any = None, stdout: Any = None, stderr: Any = None,
                                  limit: Any = _LIMIT, **kwds: Any) -> Any:
    loop: Any = get_running_loop()
    t, p = await loop.subprocess_shell(lambda: SubprocessStreamProtocol(limit, loop), cmd, stdin=stdin,
                                       stdout=stdout, stderr=stderr, **kwds)
    return Process(t, p, loop)


def _new_loop() -> Any:
    return _UnixSelectorEventLoop()


_core._maker.make = _new_loop
