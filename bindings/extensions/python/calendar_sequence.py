"""Pickling for CalendarSequence: it is rebuilt from the calendars it combines."""

from typing import Any


def extend(cls: Any) -> None:
    def __reduce__(self: Any) -> Any:
        return (type(self), (self.calendars(),))

    cls.__reduce__ = __reduce__
