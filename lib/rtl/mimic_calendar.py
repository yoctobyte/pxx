# SPDX-License-Identifier: 0BSD
"""calendar for Nil Python: dates laid out by month and year, as text or HTML.

Written from the documented behaviour. The names are the C locale's.
"""
import datetime
from enum import IntEnum
from typing import Any


class IllegalMonthError(ValueError):     # CPython: an IndexError as well
    def __init__(self, month: Any):
        super().__init__(month)
        self.month = month

    def __str__(self):
        return "bad month number " + str(self.month) + "; must be 1-12"


class IllegalWeekdayError(ValueError):
    def __init__(self, weekday: Any):
        super().__init__(weekday)
        self.weekday = weekday

    def __str__(self):
        return ("bad weekday number " + str(self.weekday)
                + "; must be 0 (Monday) to 6 (Sunday)")


class Month(IntEnum):
    JANUARY = 1
    FEBRUARY = 2
    MARCH = 3
    APRIL = 4
    MAY = 5
    JUNE = 6
    JULY = 7
    AUGUST = 8
    SEPTEMBER = 9
    OCTOBER = 10
    NOVEMBER = 11
    DECEMBER = 12

    def __repr__(self):
        return "calendar." + self.name


class Day(IntEnum):
    MONDAY = 0
    TUESDAY = 1
    WEDNESDAY = 2
    THURSDAY = 3
    FRIDAY = 4
    SATURDAY = 5
    SUNDAY = 6

    def __repr__(self):
        return "calendar." + self.name


JANUARY = Month.JANUARY
FEBRUARY = Month.FEBRUARY
MARCH = Month.MARCH
APRIL = Month.APRIL
MAY = Month.MAY
JUNE = Month.JUNE
JULY = Month.JULY
AUGUST = Month.AUGUST
SEPTEMBER = Month.SEPTEMBER
OCTOBER = Month.OCTOBER
NOVEMBER = Month.NOVEMBER
DECEMBER = Month.DECEMBER

MONDAY = Day.MONDAY
TUESDAY = Day.TUESDAY
WEDNESDAY = Day.WEDNESDAY
THURSDAY = Day.THURSDAY
FRIDAY = Day.FRIDAY
SATURDAY = Day.SATURDAY
SUNDAY = Day.SUNDAY

EPOCH = 1970
mdays = [0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]


class _Names:
    """A read-only row of names."""

    def __init__(self, names):
        self._names = names

    def __getitem__(self, i: Any):
        return self._names[i]

    def __len__(self):
        return len(self._names)

    def __iter__(self):
        return iter(self._names)


month_name = _Names(["", "January", "February", "March", "April", "May", "June",
                     "July", "August", "September", "October", "November",
                     "December"])
month_abbr = _Names(["", "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug",
                     "Sep", "Oct", "Nov", "Dec"])
day_name = _Names(["Monday", "Tuesday", "Wednesday", "Thursday", "Friday",
                   "Saturday", "Sunday"])
day_abbr = _Names(["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"])


def isleap(year):
    return year % 4 == 0 and (year % 100 != 0 or year % 400 == 0)


def _leaps_before(y):
    y = y - 1
    return y // 4 - y // 100 + y // 400


def leapdays(y1, y2):
    return _leaps_before(y2) - _leaps_before(y1)


def weekday(year, month, day):
    if not datetime.MINYEAR <= year <= datetime.MAXYEAR:
        year = 2000 + year % 400      # the calendar repeats every 400 years
    return Day(datetime.date(year, month, day).weekday())


def _days_in(year, month):
    if month == 2 and isleap(year):
        return 29
    return mdays[month]


def _check_month(month):
    if not 1 <= month <= 12:
        raise IllegalMonthError(month)


def monthrange(year, month):
    _check_month(month)
    return weekday(year, month, 1), _days_in(year, month)


def _before(year, month):
    if month == 1:
        return year - 1, 12
    return year, month - 1


def _after(year, month):
    if month == 12:
        return year + 1, 1
    return year, month + 1


def _sevens(xs):
    return [xs[i:i + 7] for i in range(0, len(xs), 7)]


class Calendar:
    def __init__(self, firstweekday=0):
        self.firstweekday = firstweekday

    def getfirstweekday(self):
        return self._firstweekday % 7

    def setfirstweekday(self, firstweekday):
        self._firstweekday = firstweekday

    firstweekday = property(getfirstweekday, setfirstweekday)

    def iterweekdays(self):
        for i in range(7):
            yield (self.firstweekday + i) % 7

    def _around(self, year, month):
        """How many days of the month before and the one after fill the weeks."""
        first, count = monthrange(year, month)
        lead = (int(first) - self.firstweekday) % 7
        return lead, count, (-(lead + count)) % 7

    def itermonthdays(self, year, month):
        lead, count, trail = self._around(year, month)
        for i in range(lead):
            yield 0
        for d in range(1, count + 1):
            yield d
        for i in range(trail):
            yield 0

    def itermonthdays2(self, year, month):
        i = self.firstweekday
        for d in self.itermonthdays(year, month):
            yield d, i % 7
            i += 1

    def itermonthdays3(self, year, month):
        lead, count, trail = self._around(year, month)
        y, m = _before(year, month)
        n = _days_in(y, m)
        for d in range(n - lead + 1, n + 1):
            yield y, m, d
        for d in range(1, count + 1):
            yield year, month, d
        y, m = _after(year, month)
        for d in range(1, trail + 1):
            yield y, m, d

    def itermonthdays4(self, year, month):
        i = self.firstweekday
        for y, m, d in self.itermonthdays3(year, month):
            yield y, m, d, i % 7
            i += 1

    def itermonthdates(self, year, month):
        for y, m, d in self.itermonthdays3(year, month):
            yield datetime.date(y, m, d)

    def monthdatescalendar(self, year, month):
        return _sevens(list(self.itermonthdates(year, month)))

    def monthdays2calendar(self, year, month):
        return _sevens(list(self.itermonthdays2(year, month)))

    def monthdayscalendar(self, year, month):
        return _sevens(list(self.itermonthdays(year, month)))

    def yeardatescalendar(self, year, width=3):
        return [[self.monthdatescalendar(year, m)
                 for m in range(s, min(s + width, 13))]
                for s in range(1, 13, width)]

    def yeardays2calendar(self, year, width=3):
        return [[self.monthdays2calendar(year, m)
                 for m in range(s, min(s + width, 13))]
                for s in range(1, 13, width)]

    def yeardayscalendar(self, year, width=3):
        return [[self.monthdayscalendar(year, m)
                 for m in range(s, min(s + width, 13))]
                for s in range(1, 13, width)]


class TextCalendar(Calendar):
    def prweek(self, theweek, width):
        print(self.formatweek(theweek, width), end="")

    def formatday(self, day, weekday, width):
        s = "" if day == 0 else "%2i" % day
        return s.center(width)

    def formatweek(self, theweek, width):
        return " ".join([self.formatday(d, wd, width) for d, wd in theweek])

    def formatweekday(self, day, width):
        name = day_name[day] if width >= 9 else day_abbr[day]
        return name[:width].center(width)

    def formatweekheader(self, width):
        return " ".join([self.formatweekday(i, width)
                         for i in self.iterweekdays()])

    def formatmonthname(self, theyear, themonth, width, withyear=True):
        _check_month(themonth)
        s = month_name[themonth]
        if withyear:
            s = s + " " + str(theyear)
        return s.center(width)

    def prmonth(self, theyear, themonth, w=0, l=0):
        print(self.formatmonth(theyear, themonth, w, l), end="")

    def formatmonth(self, theyear, themonth, w=0, l=0):
        w = max(2, w)
        l = max(1, l)
        rows = [self.formatmonthname(theyear, themonth, 7 * (w + 1) - 1),
                self.formatweekheader(w)]
        for week in self.monthdays2calendar(theyear, themonth):
            rows.append(self.formatweek(week, w))
        return "".join([r.rstrip() + "\n" * l for r in rows])

    def formatyear(self, theyear, w=2, l=1, c=6, m=3):
        w = max(2, w)
        l = max(1, l)
        c = max(2, c)
        col = 7 * (w + 1) - 1
        gap = " " * c
        end = "\n" * l
        out = [str(theyear).center(col * m + c * (m - 1)).rstrip(), end]
        first = 1
        for row in self.yeardays2calendar(theyear, m):
            names = [self.formatmonthname(theyear, first + i, col, False)
                     for i in range(len(row))]
            heads = [self.formatweekheader(w) for i in range(len(row))]
            out.append(end)
            out.append(gap.join(names).rstrip() + end)
            out.append(gap.join(heads).rstrip() + end)
            for k in range(max([len(month) for month in row])):
                cells = [self.formatweek(month[k], w) if k < len(month)
                         else " " * col for month in row]
                out.append(gap.join(cells).rstrip() + end)
            first += m
        return "".join(out)

    def pryear(self, theyear, w=0, l=0, c=6, m=3):
        print(self.formatyear(theyear, w, l, c, m), end="")


class HTMLCalendar(Calendar):
    cssclasses = ["mon", "tue", "wed", "thu", "fri", "sat", "sun"]
    cssclasses_weekday_head = cssclasses
    cssclass_noday = "noday"
    cssclass_month_head = "month"
    cssclass_month = "month"
    cssclass_year_head = "year"
    cssclass_year = "year"

    def formatday(self, day, weekday):
        if day == 0:
            return '<td class="%s">&nbsp;</td>' % self.cssclass_noday
        return '<td class="%s">%d</td>' % (self.cssclasses[weekday], day)

    def formatweek(self, theweek):
        return "<tr>" + "".join([self.formatday(d, wd) for d, wd in theweek]) + "</tr>"

    def formatweekday(self, day):
        return '<th class="%s">%s</th>' % (self.cssclasses_weekday_head[day],
                                           day_abbr[day])

    def formatweekheader(self):
        return ("<tr>" + "".join([self.formatweekday(i)
                                  for i in self.iterweekdays()]) + "</tr>")

    def formatmonthname(self, theyear, themonth, withyear=True):
        _check_month(themonth)
        s = month_name[themonth]
        if withyear:
            s = s + " " + str(theyear)
        return '<tr><th colspan="7" class="%s">%s</th></tr>' % (
            self.cssclass_month_head, s)

    def formatmonth(self, theyear, themonth, withyear=True):
        rows = ['<table border="0" cellpadding="0" cellspacing="0" class="%s">'
                % self.cssclass_month,
                self.formatmonthname(theyear, themonth, withyear),
                self.formatweekheader()]
        for week in self.monthdays2calendar(theyear, themonth):
            rows.append(self.formatweek(week))
        rows.append("</table>")
        return "\n".join(rows) + "\n"

    def formatyear(self, theyear, width=3):
        width = max(width, 1)
        out = ['<table border="0" cellpadding="0" cellspacing="0" class="%s">'
               % self.cssclass_year, "\n",
               '<tr><th colspan="%d" class="%s">%s</th></tr>' % (
                   width, self.cssclass_year_head, theyear)]
        for s in range(1, 13, width):
            out.append("<tr>")
            for m in range(s, min(s + width, 13)):
                out.append("<td>" + self.formatmonth(theyear, m, False) + "</td>")
            out.append("</tr>")
        out.append("</table>")
        return "".join(out)

    def formatyearpage(self, theyear, width=3, css="calendar.css", encoding=None):
        if encoding is None:
            encoding = "utf-8"
        rows = ['<?xml version="1.0" encoding="%s"?>' % encoding,
                '<!DOCTYPE html PUBLIC "-//W3C//DTD XHTML 1.0 Strict//EN" '
                '"http://www.w3.org/TR/xhtml1/DTD/xhtml1-strict.dtd">',
                "<html>", "<head>",
                '<meta http-equiv="Content-Type" content="text/html; charset=%s" />'
                % encoding]
        if css is not None:
            rows.append('<link rel="stylesheet" type="text/css" href="%s" />' % css)
        rows += ["<title>Calendar for %d</title>" % theyear, "</head>", "<body>",
                 self.formatyear(theyear, width) + "</body>", "</html>"]
        return ("\n".join(rows) + "\n").encode(encoding, "xmlcharrefreplace")


class LocaleTextCalendar(TextCalendar):
    def __init__(self, firstweekday=0, locale=None):
        super().__init__(firstweekday)
        self.locale = locale


class LocaleHTMLCalendar(HTMLCalendar):
    def __init__(self, firstweekday=0, locale=None):
        super().__init__(firstweekday)
        self.locale = locale


c = TextCalendar()


def firstweekday():
    return c.getfirstweekday()


def setfirstweekday(firstweekday):
    if not 0 <= firstweekday <= 6:
        raise IllegalWeekdayError(firstweekday)
    c.setfirstweekday(firstweekday)


def monthcalendar(year, month):
    return c.monthdayscalendar(year, month)


def prweek(theweek, width):
    c.prweek(theweek, width)


def week(theweek, width):
    return c.formatweek(theweek, width)


def weekheader(width):
    return c.formatweekheader(width)


def prmonth(theyear, themonth, w=0, l=0):
    c.prmonth(theyear, themonth, w, l)


def month(theyear, themonth, w=0, l=0):
    return c.formatmonth(theyear, themonth, w, l)


def calendar(theyear, w=2, l=1, c=6, m=3):
    return _text().formatyear(theyear, w, l, c, m)


def _text():
    return c


def prcal(theyear, w=0, l=0, c=6, m=3):
    _text().pryear(theyear, w, l, c, m)


def formatstring(cols, colwidth=20, spacing=6):
    return (" " * spacing).join([s.center(colwidth) for s in cols])


def format(cols, colwidth=20, spacing=6):
    print(formatstring(cols, colwidth, spacing))


def timegm(tuple: Any):
    """Seconds since the epoch for a UTC time: time.gmtime's inverse."""
    days = datetime.date(tuple[0], tuple[1], 1).toordinal() - 719163 + tuple[2] - 1
    return ((days * 24 + tuple[3]) * 60 + tuple[4]) * 60 + tuple[5]
