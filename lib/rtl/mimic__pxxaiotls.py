# SPDX-License-Identifier: 0BSD
"""asyncio over TLS, the client's side: `ssl=` of create_connection and
open_connection, loop.start_tls and StreamWriter.start_tls. The compiler brings
this file for a program that imports asyncio and names `ssl` or `start_tls`;
without it _pxxaionet refuses them.
"""
import ssl as _ssl
from typing import Any

import _pxxaionet as _net
from _pxxaionet import BufferedProtocol, Protocol, Transport


def _deliver(p: Any, data: Any) -> None:
    if not isinstance(p, BufferedProtocol):
        p.data_received(data)
        return
    while data:
        buf: Any = p.get_buffer(len(data))
        n = min(len(buf), len(data))
        buf[:n] = data[:n]
        p.buffer_updated(n)
        data = data[n:]


class _TLSTransport(Transport):
    """What the program's protocol gets. What it writes goes to the transport
    below at once, so the buffer and its limits are that one's."""

    def __init__(self, tls: Any, low: Any) -> None:
        super().__init__(None)
        self._tls: Any = tls
        self._low: Any = low

    def get_extra_info(self, name: Any, default: Any = None) -> Any:
        if name == "ssl_object":
            return self._tls._obj
        if name == "sslcontext":
            return self._tls._obj.context
        return self._low.get_extra_info(name, default)

    def write(self, data: Any) -> None:
        if not isinstance(data, (bytes, bytearray, memoryview)):
            raise TypeError("data argument must be a bytes-like object, not %r" % (type(data).__name__,))
        self._tls._write(data)

    def writelines(self, list_of_data: Any) -> None:
        self.write(b"".join(list_of_data))

    def can_write_eof(self) -> Any:
        return False

    def write_eof(self) -> None:
        raise NotImplementedError

    def set_write_buffer_limits(self, high: Any = None, low: Any = None) -> None:
        self._low.set_write_buffer_limits(high, low)

    def get_write_buffer_limits(self) -> Any:
        return self._low.get_write_buffer_limits()

    def get_write_buffer_size(self) -> Any:
        return self._low.get_write_buffer_size()

    def is_reading(self) -> Any:
        return not self._tls._closing and not self._tls._paused

    def pause_reading(self) -> None:
        self._tls._pause()

    def resume_reading(self) -> None:
        self._tls._resume()

    def set_protocol(self, protocol: Any) -> None:
        self._tls._app = protocol

    def get_protocol(self) -> Any:
        return self._tls._app

    def is_closing(self) -> Any:
        return self._tls._closing

    def close(self) -> None:
        self._tls._close()

    def abort(self) -> None:
        self._tls._closing = True
        self._low.abort()

    def _lost(self, exc: Any) -> None:
        self._tls._closing = True
        self._low._lost(exc)


class _TLS(Protocol):
    """The protocol of the transport below, with the program's own above it."""

    def __init__(self, loop: Any, app: Any, context: Any, server_hostname: Any, waiter: Any, handshake_timeout: Any,
                 shutdown_timeout: Any, made: bool) -> None:
        if context is True:
            context = _ssl.create_default_context()
        elif not isinstance(context, _ssl.SSLContext):
            raise TypeError("sslcontext is expected to be an instance of ssl.SSLContext, got %r" % (context,))
        if handshake_timeout is None:
            handshake_timeout = 60.0
        elif handshake_timeout <= 0:
            raise ValueError("ssl_handshake_timeout should be a positive number, got %s" % (handshake_timeout,))
        if shutdown_timeout is None:
            shutdown_timeout = 30.0
        elif shutdown_timeout <= 0:
            raise ValueError("ssl_shutdown_timeout should be a positive number, got %s" % (shutdown_timeout,))
        self._loop: Any = loop
        self._app: Any = app
        self._waiter: Any = waiter
        self._hs_time: Any = handshake_timeout
        self._end_time: Any = shutdown_timeout
        self._made = made
        self._in: Any = _ssl.MemoryBIO()
        self._out: Any = _ssl.MemoryBIO()
        self._obj: Any = context.wrap_bio(self._in, self._out, server_hostname=server_hostname)
        self._low: Any = None
        self._timer: Any = None
        self._transport: Any = None
        self._ready = False
        self._closing = False
        self._paused = False
        self._ended = False
        self._gone = False

    # -- called by the transport below

    def connection_made(self, transport: Any) -> None:
        self._low = transport
        self._timer = self._loop.call_later(self._hs_time, self._late)
        self._shake()

    def data_received(self, data: Any) -> None:
        if self._gone:
            return
        self._in.write(data)
        if not self._ready:
            self._shake()
        elif self._closing:
            self._end()
        else:
            self._pump()

    def eof_received(self) -> Any:
        if self._gone:
            return False
        if not self._ready:
            self._failed(ConnectionResetError())
            return False
        self._in.write_eof()
        if self._closing:
            self._low.close()
        else:
            self._pump()
        # a program that has paused still gets what came
        return self._paused and not self._closing

    def pause_writing(self) -> None:
        if self._ready:
            self._app.pause_writing()

    def resume_writing(self) -> None:
        if self._ready:
            self._app.resume_writing()

    def connection_lost(self, exc: Any) -> None:
        self._stop_timer()
        app: Any = self._app
        self._app = None
        self._transport = None      # which has this object
        if self._gone:
            return
        self._gone = True
        self._closing = True
        if self._ready:
            app.connection_lost(exc)
        else:
            self._tell(ConnectionResetError() if exc is None else exc)

    # -- the handshake

    def _stop_timer(self) -> None:
        if self._timer is not None:
            self._timer.cancel()
            self._timer = None

    def _tell(self, exc: Any) -> None:
        w: Any = self._waiter
        self._waiter = None
        if w is not None and not w.done():
            if exc is None:
                w.set_result(self._transport)
            else:
                w.set_exception(exc)

    def _late(self) -> None:
        self._timer = None
        self._failed(ConnectionAbortedError("SSL handshake is taking longer than %s seconds: aborting the connection"
                                            % (self._hs_time,)))

    def _failed(self, exc: Any) -> None:
        self._stop_timer()
        self._gone = True
        self._closing = True
        self._tell(exc)
        self._low.abort()

    def _flush(self) -> None:
        if self._out.pending:
            self._low.write(self._out.read())

    def _shake(self) -> None:
        try:
            self._obj.do_handshake()
        except _ssl.SSLWantReadError:
            self._flush()
            return
        except Exception as e:
            self._flush()
            self._failed(e)
            return
        self._stop_timer()
        self._ready = True
        self._transport = _TLSTransport(self, self._low)
        self._flush()
        if self._made:
            self._app.connection_made(self._transport)
        self._tell(None)
        # what came along with the server's last message: after the program
        # that waits for the connection has had its turn
        self._loop.call_soon(self._pump)

    # -- data

    def _pump(self) -> None:
        """Hand on what is there, as far as the program takes it."""
        end = False
        while not end and not self._paused and not self._closing and not self._ended and not self._gone:
            parts: Any = []
            size = 0
            fault: Any = None
            while size < 262144:
                try:
                    part: Any = self._obj.read(65536)
                except _ssl.SSLWantReadError:
                    end = True
                    break
                except _ssl.SSLEOFError:
                    # the connection ended without the peer's farewell: an end
                    # like any other here, as in CPython
                    self._ended = True
                    break
                except Exception as e:
                    fault = e
                    break
                if not part:
                    self._ended = True
                    break
                parts.append(part)
                size += len(part)
            self._flush()
            if size:
                _deliver(self._app, parts[0] if len(parts) == 1 else b"".join(parts))
            if fault is not None:
                self._closing = True
                self._low._lost(fault)
            elif self._ended:
                if not self._closing:
                    self._app.eof_received()
                    self._close()

    def _write(self, data: Any) -> None:
        if self._closing or self._gone or not data:
            return
        try:
            self._obj.write(data)
        except _ssl.SSLZeroReturnError:
            return
        except Exception as e:
            self._closing = True
            self._low._lost(e)
            return
        self._flush()

    def _pause(self) -> None:
        if self._closing or self._paused:
            return
        self._paused = True
        self._low.pause_reading()

    def _resume(self) -> None:
        if self._closing or not self._paused:
            return
        self._paused = False
        self._low.resume_reading()
        self._loop.call_soon(self._pump)

    # -- the end

    def _close(self) -> None:
        if self._closing:
            return
        self._closing = True
        if self._paused:
            self._paused = False
            self._low.resume_reading()
        self._timer = self._loop.call_later(self._end_time, self._end_late)
        self._end()

    def _end(self) -> None:
        """Say farewell, and wait for the peer's."""
        try:
            self._obj.unwrap()
        except _ssl.SSLWantReadError:
            self._flush()
            return
        except Exception:
            pass
        self._flush()
        self._low.close()

    def _end_late(self) -> None:
        self._timer = None
        self._low._lost(TimeoutError("SSL shutdown timed out"))


_net._use_tls(_TLS)
