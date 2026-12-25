# SPDX-License-Identifier: 0BSD
# email.errors


class MessageError(Exception):
    """Something is wrong with a message."""


class MessageParseError(MessageError):
    """...found while reading it."""


class HeaderParseError(MessageParseError):
    """...in a header."""


class BoundaryError(MessageParseError):
    """...with the lines between the parts."""


class MultipartConversionError(MessageError, TypeError):
    """A part cannot be added to what is no multipart."""


class CharsetError(MessageError):
    """An unknown character set."""


class HeaderWriteError(MessageError):
    """A header would come out as something else."""


class MessageDefect(ValueError):
    """A mistake in a message that was read all the same: see .defects."""

    def __init__(self, line=None):
        self.line = line
        if line is None:
            super().__init__()
        else:
            super().__init__(line)


class NoBoundaryInMultipartDefect(MessageDefect):
    pass


class StartBoundaryNotFoundDefect(MessageDefect):
    pass


class CloseBoundaryNotFoundDefect(MessageDefect):
    pass


class FirstHeaderLineIsContinuationDefect(MessageDefect):
    pass


class MisplacedEnvelopeHeaderDefect(MessageDefect):
    pass


class MissingHeaderBodySeparatorDefect(MessageDefect):
    pass


MalformedHeaderDefect = MissingHeaderBodySeparatorDefect


class MultipartInvariantViolationDefect(MessageDefect):
    pass


class InvalidMultipartContentTransferEncodingDefect(MessageDefect):
    pass


class UndecodableBytesDefect(MessageDefect):
    pass


class InvalidBase64PaddingDefect(MessageDefect):
    pass


class InvalidBase64CharactersDefect(MessageDefect):
    pass


class InvalidBase64LengthDefect(MessageDefect):
    pass


class HeaderDefect(MessageDefect):
    """A mistake in one header."""


class InvalidHeaderDefect(HeaderDefect):
    pass


class HeaderMissingRequiredValue(HeaderDefect):
    pass


class NonPrintableDefect(HeaderDefect):
    def __init__(self, non_printables):
        super().__init__(non_printables)
        self.non_printables = non_printables

    def __str__(self):
        return "the following ASCII non-printables found in header: " + str(self.non_printables)


class ObsoleteHeaderDefect(HeaderDefect):
    pass


class NonASCIILocalPartDefect(HeaderDefect):
    pass


class InvalidDateDefect(HeaderDefect):
    pass
