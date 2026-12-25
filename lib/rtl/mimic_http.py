# SPDX-License-Identifier: 0BSD
# http: the status codes and the methods.
from enum import IntEnum, StrEnum

__all__ = ["HTTPStatus", "HTTPMethod"]


class HTTPStatus(IntEnum):
    CONTINUE = 100
    SWITCHING_PROTOCOLS = 101
    PROCESSING = 102
    EARLY_HINTS = 103
    OK = 200
    CREATED = 201
    ACCEPTED = 202
    NON_AUTHORITATIVE_INFORMATION = 203
    NO_CONTENT = 204
    RESET_CONTENT = 205
    PARTIAL_CONTENT = 206
    MULTI_STATUS = 207
    ALREADY_REPORTED = 208
    IM_USED = 226
    MULTIPLE_CHOICES = 300
    MOVED_PERMANENTLY = 301
    FOUND = 302
    SEE_OTHER = 303
    NOT_MODIFIED = 304
    USE_PROXY = 305
    TEMPORARY_REDIRECT = 307
    PERMANENT_REDIRECT = 308
    BAD_REQUEST = 400
    UNAUTHORIZED = 401
    PAYMENT_REQUIRED = 402
    FORBIDDEN = 403
    NOT_FOUND = 404
    METHOD_NOT_ALLOWED = 405
    NOT_ACCEPTABLE = 406
    PROXY_AUTHENTICATION_REQUIRED = 407
    REQUEST_TIMEOUT = 408
    CONFLICT = 409
    GONE = 410
    LENGTH_REQUIRED = 411
    PRECONDITION_FAILED = 412
    CONTENT_TOO_LARGE = 413
    REQUEST_ENTITY_TOO_LARGE = 413
    URI_TOO_LONG = 414
    REQUEST_URI_TOO_LONG = 414
    UNSUPPORTED_MEDIA_TYPE = 415
    RANGE_NOT_SATISFIABLE = 416
    REQUESTED_RANGE_NOT_SATISFIABLE = 416
    EXPECTATION_FAILED = 417
    IM_A_TEAPOT = 418
    MISDIRECTED_REQUEST = 421
    UNPROCESSABLE_CONTENT = 422
    UNPROCESSABLE_ENTITY = 422
    LOCKED = 423
    FAILED_DEPENDENCY = 424
    TOO_EARLY = 425
    UPGRADE_REQUIRED = 426
    PRECONDITION_REQUIRED = 428
    TOO_MANY_REQUESTS = 429
    REQUEST_HEADER_FIELDS_TOO_LARGE = 431
    UNAVAILABLE_FOR_LEGAL_REASONS = 451
    INTERNAL_SERVER_ERROR = 500
    NOT_IMPLEMENTED = 501
    BAD_GATEWAY = 502
    SERVICE_UNAVAILABLE = 503
    GATEWAY_TIMEOUT = 504
    HTTP_VERSION_NOT_SUPPORTED = 505
    VARIANT_ALSO_NEGOTIATES = 506
    INSUFFICIENT_STORAGE = 507
    LOOP_DETECTED = 508
    NOT_EXTENDED = 510
    NETWORK_AUTHENTICATION_REQUIRED = 511

    @property
    def phrase(self) -> str:
        return phrase_of(self.value)

    @property
    def description(self) -> str:
        return _ABOUT.get(self.value, "")

    @property
    def is_informational(self) -> bool:
        return 100 <= self.value <= 199

    @property
    def is_success(self) -> bool:
        return 200 <= self.value <= 299

    @property
    def is_redirection(self) -> bool:
        return 300 <= self.value <= 399

    @property
    def is_client_error(self) -> bool:
        return 400 <= self.value <= 499

    @property
    def is_server_error(self) -> bool:
        return 500 <= self.value <= 599


# where the phrase is not the name in title case
_PHRASES: dict = {
    200: "OK", 203: "Non-Authoritative Information", 207: "Multi-Status",
    226: "IM Used", 414: "URI Too Long", 418: "I'm a Teapot", 505: "HTTP Version Not Supported",
}

_NAMES: dict = {}


def phrase_of(code: int) -> str:
    """The phrase that goes with a status number, "" for an unknown one."""
    p = _PHRASES.get(code)
    if p is not None:
        return p
    if not _NAMES:
        for s in HTTPStatus:
            _NAMES[s.value] = s.name.replace("_", " ").title()
    return _NAMES.get(code, "")


_ABOUT: dict = {
    100: "Go on and send the body",
    101: "The protocol changes as asked",
    102: "Still working on it",
    103: "Some headers ahead of the answer",
    200: "The answer follows",
    201: "It was made",
    202: "It will be handled later",
    203: "The answer was changed on its way",
    204: "Done, there is nothing to send",
    205: "Done, clear the form",
    206: "A part of it follows",
    207: "Several results in one body",
    208: "Reported before",
    226: "The changes that were asked for follow",
    300: "There are several to choose from",
    301: "It has moved for good",
    302: "It is elsewhere for now",
    303: "Look elsewhere for the answer",
    304: "It is still the same",
    305: "Only through a proxy",
    307: "It is elsewhere for now",
    308: "It has moved for good",
    400: "The request could not be understood",
    401: "Say who you are first",
    402: "It has to be paid for",
    403: "You may not have this",
    404: "There is nothing here by that name",
    405: "That method does not work on this",
    406: "Not to be had in a form you accept",
    407: "Say who you are to the proxy first",
    408: "The request took too long",
    409: "It clashes with how things stand",
    410: "It was here and will not come back",
    411: "The length of the body must be given",
    412: "A condition in the headers does not hold",
    413: "The body is too large",
    414: "The address is too long",
    415: "The body is of a kind not handled here",
    416: "There is no such part",
    417: "What was expected cannot be met",
    418: "This is a teapot and makes no coffee",
    421: "Sent to the wrong server",
    422: "Understood, but it cannot be carried out",
    423: "It is locked",
    424: "Something it depends on failed",
    425: "Too early: the request might be repeated",
    426: "Use a newer protocol",
    428: "The request must state a condition",
    429: "Too many requests, slow down",
    431: "The headers are too large",
    451: "Kept back by law",
    500: "Something went wrong in the server",
    501: "The server cannot do that",
    502: "The server behind this one gave a bad answer",
    503: "The server is too busy or down for now",
    504: "The server behind this one did not answer in time",
    505: "That version of HTTP is not spoken here",
    506: "The server is set up wrongly",
    507: "There is no room to store it",
    508: "The request goes round in circles",
    510: "The request needs an extension",
    511: "Log in to the network first",
}


class HTTPMethod(StrEnum):
    CONNECT = "CONNECT"
    DELETE = "DELETE"
    GET = "GET"
    HEAD = "HEAD"
    OPTIONS = "OPTIONS"
    PATCH = "PATCH"
    POST = "POST"
    PUT = "PUT"
    TRACE = "TRACE"

    @property
    def description(self) -> str:
        return _METHODS[self.value]


_METHODS: dict = {
    "CONNECT": "Open a tunnel to the server.",
    "DELETE": "Take it away.",
    "GET": "Fetch it.",
    "HEAD": "Fetch its headers alone.",
    "OPTIONS": "Ask what can be done with it.",
    "PATCH": "Change a part of it.",
    "POST": "Hand it data to work on.",
    "PUT": "Put this in its place.",
    "TRACE": "Send the request back as it arrived.",
}
