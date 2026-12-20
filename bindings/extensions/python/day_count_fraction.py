"""Pickling for DayCountFraction: it is rebuilt from its name and, for BUS/252, its
calendar.

The generated rule would keep the name only, and BUS/252 cannot be read back without its
calendar. A calendar written in Python is pickled with the rule; one that C++ made
cannot be pickled, so pickle.dumps refuses the rule rather than pickle.loads failing
later.
"""

from typing import Any


def extend(cls: Any) -> None:
    def __reduce__(self: Any) -> Any:
        holidays = self.holiday_list
        if holidays is None:
            return (type(self), (self.to_string(),))
        return (type(self), (self.to_string(), holidays))

    cls.__reduce__ = __reduce__
