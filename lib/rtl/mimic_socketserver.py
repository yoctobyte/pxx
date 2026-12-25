# SPDX-License-Identifier: 0BSD
"""socketserver: servers that hand each request to a handler class.

The threading mix-ins need a program built with --threadsafe; without it they
raise at the first request.
"""
from typing import Any
import os
import io
import sys
import time
import socket
import selectors

try:
    import threading
except ImportError:
    threading = None

__all__ = ["BaseServer", "TCPServer", "UDPServer", "ForkingUDPServer", "ForkingTCPServer",
           "BaseRequestHandler", "StreamRequestHandler", "DatagramRequestHandler", "ForkingMixIn",
           "ThreadingMixIn", "ThreadingUDPServer", "ThreadingTCPServer", "UnixStreamServer",
           "UnixDatagramServer", "ThreadingUnixStreamServer", "ThreadingUnixDatagramServer",
           "ForkingUnixStreamServer", "ForkingUnixDatagramServer"]


class BaseServer:
    timeout: Any = None

    def __init__(self, server_address: Any, RequestHandlerClass: Any):
        self.server_address: Any = server_address
        self.RequestHandlerClass: Any = RequestHandlerClass
        self._stop = False
        self.socket: Any = None

    def server_activate(self) -> None:
        pass

    def fileno(self) -> int:
        return self.socket.fileno()

    def serve_forever(self, poll_interval: Any = 0.5) -> None:
        self._stop = False
        with selectors.DefaultSelector() as sel:
            sel.register(self.fileno(), selectors.EVENT_READ)
            while not self._stop:
                ready: Any = sel.select(poll_interval)
                if self._stop:
                    break
                if ready:
                    self._handle_request_noblock()
                self.service_actions()
        self._stop = False

    def shutdown(self) -> None:
        self._stop = True

    def service_actions(self) -> None:
        pass

    def handle_request(self) -> None:
        wait: Any = self.socket.gettimeout()
        if wait is None:
            wait = self.timeout
        elif self.timeout is not None:
            wait = min(wait, self.timeout)
        end: Any = None
        if wait is not None:
            end = time.monotonic() + wait
        with selectors.DefaultSelector() as sel:
            sel.register(self.fileno(), selectors.EVENT_READ)
            while True:
                if sel.select(wait):
                    self._handle_request_noblock()
                    return
                if end is not None:
                    wait = end - time.monotonic()
                    if wait < 0:
                        self.handle_timeout()
                        return

    def _handle_request_noblock(self) -> None:
        try:
            pair: Any = self.get_request()
        except OSError:
            return
        request: Any = pair[0]
        client_address: Any = pair[1]
        if self.verify_request(request, client_address):
            try:
                self.process_request(request, client_address)
            except Exception:
                self.handle_error(request, client_address)
                self.shutdown_request(request)
        else:
            self.shutdown_request(request)

    def get_request(self) -> Any:
        raise NotImplementedError()

    def handle_timeout(self) -> None:
        pass

    def verify_request(self, request: Any, client_address: Any) -> Any:
        return True

    def process_request(self, request: Any, client_address: Any) -> None:
        self.finish_request(request, client_address)
        self.shutdown_request(request)

    def server_close(self) -> None:
        pass

    def finish_request(self, request: Any, client_address: Any) -> None:
        self.RequestHandlerClass(request, client_address, self)

    def shutdown_request(self, request: Any) -> None:
        self.close_request(request)

    def close_request(self, request: Any) -> None:
        pass

    def handle_error(self, request: Any, client_address: Any) -> None:
        import traceback
        print("-" * 40, file=sys.stderr)
        print("Exception occurred during processing of request from", client_address, file=sys.stderr)
        traceback.print_exc()
        print("-" * 40, file=sys.stderr)

    def __enter__(self) -> Any:
        return self

    def __exit__(self, *args: Any) -> None:
        self.server_close()


class TCPServer(BaseServer):
    address_family: Any = socket.AF_INET
    socket_type: Any = socket.SOCK_STREAM
    request_queue_size: Any = 5
    allow_reuse_address: Any = False
    allow_reuse_port: Any = False

    def __init__(self, server_address: Any, RequestHandlerClass: Any, bind_and_activate: Any = True):
        BaseServer.__init__(self, server_address, RequestHandlerClass)
        self.socket = socket.socket(self.address_family, self.socket_type)
        if bind_and_activate:
            try:
                self.server_bind()
                self.server_activate()
            except:
                self.server_close()
                raise

    def server_bind(self) -> None:
        if self.allow_reuse_address:
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.socket.bind(self.server_address)
        self.server_address = self.socket.getsockname()

    def server_activate(self) -> None:
        self.socket.listen(self.request_queue_size)

    def server_close(self) -> None:
        self.socket.close()

    def get_request(self) -> Any:
        return self.socket.accept()

    def shutdown_request(self, request: Any) -> None:
        try:
            request.shutdown(socket.SHUT_WR)
        except OSError:
            pass
        self.close_request(request)

    def close_request(self, request: Any) -> None:
        request.close()


class UDPServer(TCPServer):
    socket_type: Any = socket.SOCK_DGRAM
    max_packet_size: Any = 8192

    def get_request(self) -> Any:
        pair: Any = self.socket.recvfrom(self.max_packet_size)
        return (pair[0], self.socket), pair[1]

    def server_activate(self) -> None:
        pass

    def shutdown_request(self, request: Any) -> None:
        self.close_request(request)

    def close_request(self, request: Any) -> None:
        pass


class BaseRequestHandler:
    def __init__(self, request: Any, client_address: Any, server: Any):
        self.request: Any = request
        self.client_address: Any = client_address
        self.server: Any = server
        self.setup()
        try:
            self.handle()
        finally:
            self.finish()

    def setup(self) -> None:
        pass

    def handle(self) -> None:
        pass

    def finish(self) -> None:
        pass


class StreamRequestHandler(BaseRequestHandler):
    rbufsize: Any = -1
    wbufsize: Any = 0
    timeout: Any = None
    disable_nagle_algorithm: Any = False

    def setup(self) -> None:
        self.connection: Any = self.request
        if self.timeout is not None:
            self.connection.settimeout(self.timeout)
        if self.disable_nagle_algorithm:
            self.connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, True)
        self.rfile: Any = self.connection.makefile("rb", self.rbufsize)
        if self.wbufsize == 0:
            self.wfile: Any = _SocketWriter(self.connection)
        else:
            self.wfile = self.connection.makefile("wb", self.wbufsize)

    def finish(self) -> None:
        if not self.wfile.closed:
            try:
                self.wfile.flush()
            except OSError:
                pass            # the other side has gone
        self.wfile.close()
        self.rfile.close()


class _SocketWriter:
    def __init__(self, sock: Any):
        self._sock: Any = sock
        self.closed: Any = False

    def writable(self) -> bool:
        return True

    def write(self, b: Any) -> int:
        self._sock.sendall(b)
        return len(b)

    def fileno(self) -> int:
        return self._sock.fileno()

    def flush(self) -> None:
        pass

    def close(self) -> None:
        self.closed = True


class DatagramRequestHandler(BaseRequestHandler):
    def setup(self) -> None:
        self.packet: Any = self.request[0]
        self.socket: Any = self.request[1]
        self.rfile: Any = io.BytesIO(self.packet)
        self.wfile: Any = io.BytesIO()

    def finish(self) -> None:
        self.socket.sendto(self.wfile.getvalue(), self.client_address)


class ForkingMixIn:
    """Each request in a process of its own."""
    timeout: Any = 300
    active_children: Any = None
    max_children: Any = 40
    block_on_close: Any = True

    def collect_children(self, *, blocking: Any = False) -> None:
        kids: Any = self.active_children
        if not kids:
            return
        while len(kids) >= self.max_children:
            try:
                pid, status = os.waitpid(-1, 0)
                kids.discard(pid)
            except ChildProcessError:
                kids.clear()
            except OSError:
                break
        for pid in list(kids):
            try:
                got, status = os.waitpid(pid, 0 if blocking else os.WNOHANG)
                if got:
                    kids.discard(got)
            except ChildProcessError:
                kids.discard(pid)
            except OSError:
                pass

    def handle_timeout(self) -> None:
        self.collect_children()

    def service_actions(self) -> None:
        self.collect_children()

    def process_request(self, request: Any, client_address: Any) -> None:
        me: Any = self
        pid = os.fork()
        if pid:
            if self.active_children is None:
                self.active_children = set()
            self.active_children.add(pid)
            me.close_request(request)
            return
        status = 1
        try:
            me.finish_request(request, client_address)
            status = 0
        except Exception:
            me.handle_error(request, client_address)
        finally:
            try:
                me.shutdown_request(request)
            finally:
                sys.stdout.flush()
                os._exit(status)

    def server_close(self) -> None:
        me: Any = self
        me.socket.close()
        self.collect_children(blocking=self.block_on_close)


class ForkingUDPServer(ForkingMixIn, UDPServer):
    pass


class ForkingTCPServer(ForkingMixIn, TCPServer):
    pass


class ThreadingMixIn:
    """Each request in a thread of its own."""
    daemon_threads = False
    block_on_close = True
    _running: Any = None

    def process_request_thread(self, request: Any, client_address: Any) -> None:
        me: Any = self
        try:
            me.finish_request(request, client_address)
        except Exception:
            me.handle_error(request, client_address)
        finally:
            me.shutdown_request(request)

    def process_request(self, request: Any, client_address: Any) -> None:
        if threading is None:
            raise RuntimeError("a threading server needs a program built with --threadsafe")
        t: Any = threading.Thread(target=self.process_request_thread, args=(request, client_address),
                                  daemon=self.daemon_threads)
        if not self.daemon_threads and self.block_on_close:
            alive: list = [t]
            if self._running is not None:
                alive += [x for x in self._running if x.is_alive()]
            self._running = alive
        t.start()

    def server_close(self) -> None:
        me: Any = self
        me.socket.close()
        waiting: Any = self._running
        self._running = None
        if waiting is not None:
            for t in waiting:
                t.join()


class ThreadingUDPServer(ThreadingMixIn, UDPServer):
    pass


class ThreadingTCPServer(ThreadingMixIn, TCPServer):
    pass


class UnixStreamServer(TCPServer):
    address_family = socket.AF_UNIX


class UnixDatagramServer(UDPServer):
    address_family = socket.AF_UNIX


class ThreadingUnixStreamServer(ThreadingMixIn, UnixStreamServer):
    pass


class ThreadingUnixDatagramServer(ThreadingMixIn, UnixDatagramServer):
    pass


class ForkingUnixStreamServer(ForkingMixIn, UnixStreamServer):
    pass


class ForkingUnixDatagramServer(ForkingMixIn, UnixDatagramServer):
    pass
