// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

using System;
using System.Collections.Generic;
using System.Linq;
using Khwarizmi.Datetime;

/// <summary>The C# binding of DateTime: ctest runs it as DateTime.bindings.csharp.DateTimeCSharpCheck.</summary>
public static class DateTimeCSharpCheck
{
    static int checks;

    static void Check(bool ok, string what)
    {
        checks++;
        if (!ok) throw new Exception("check failed: " + what);
        Console.WriteLine("ok   " + what);
    }

    static DateOnly D(int y, int m, int day) => new DateOnly(y, m, day);

    static Exception? Thrown(Action action)
    {
        try { action(); } catch (Exception e) { return e; }
        return null;
    }

    static List<DateOnly?> Days(params DateOnly[] days) => days.Select(d => (DateOnly?)d).ToList();

    /// <summary>A convention written in C#: the C++ side calls back into it.</summary>
    sealed class NextDay : BusinessDayConvention
    {
        public override DateOnly? Adjust(DateOnly? baseDate) => baseDate!.Value.AddDays(1);
    }

    public static int Main()
    {
        Check(MarketTenor.FromString("DEC27").ToString() == "Z27", "futures alias");
        Check(MarketTenor.FromString("BOCT").MonthBoundary(2027) == D(2027, 10, 1), "named month");
        Check(Thrown(() => MarketTenor.FromString("BOCT27")) != null, "reject fixed date as tenor");
        Check(Thrown(() => MarketTenor.FromString("OCT")) != null, "reject bare month");

        var holidays = Days(D(2026, 12, 25), D(2027, 1, 1));
        var cal = new CalendarSingle(Weekend.SaturdaySunday, holidays);
        Check(cal.WeekendType() == Weekend.SaturdaySunday, "weekend type round-trips");
        Check(cal.Dates().SequenceEqual(holidays), "holidays round-trip");
        Check(cal.HasHolidays() && cal.HasWeekends(), "has weekends and holidays");
        Check(!cal.IsBusinessDay(D(2026, 12, 25)), "Christmas is not a business day");
        Check(!cal.IsBusinessDay(D(2026, 12, 26)), "Saturday is not a business day");
        Check(cal.IsBusinessDay(D(2026, 12, 24)), "Dec 24 is a business day");
        Check(cal.NextBusinessDay(D(2026, 12, 25)) == D(2026, 12, 28), "next business day skips holiday and weekend");
        Check(cal.PreviousBusinessDay(D(2027, 1, 1)) == D(2026, 12, 31), "previous business day");
        Check(cal.AddBusinessDays(D(2026, 12, 24), 1) == D(2026, 12, 28), "add 1 business day");
        Check(cal.AddBusinessDays(D(2026, 12, 28), -1) == D(2026, 12, 24), "subtract 1 business day");

        // Counts against a day-by-day count in C#, over many windows.
        var plain = new CalendarSingle(Weekend.SaturdaySunday);
        var testHolidays = new List<DateOnly>
        {
            D(2026, 1, 1), D(2026, 4, 3), D(2026, 4, 6), D(2026, 5, 25), D(2026, 7, 4), D(2026, 8, 31),
            D(2026, 12, 24), D(2026, 12, 25), D(2026, 12, 28), D(2026, 12, 29), D(2026, 12, 30), D(2026, 12, 31),
            D(2027, 1, 1), D(2027, 1, 4), D(2027, 3, 26), D(2027, 3, 27),
        };
        var withHolidays = new CalendarSingle(Weekend.SaturdaySunday, testHolidays.Select(d => (DateOnly?)d).ToList());
        int windows = 0, wrong = 0;
        foreach (var cal2 in new[] { plain, withHolidays })
        {
            for (int start = 0; start < 400; start += 7)
            {
                foreach (int len in new[] { 1, 5, 30, 100, 251, 363, 400 })
                {
                    var from = D(2026, 1, 1).AddDays(start);
                    var to = from.AddDays(len);
                    int expected = 0;
                    for (var day = from; day < to; day = day.AddDays(1))
                    {
                        bool weekend = day.DayOfWeek is DayOfWeek.Saturday or DayOfWeek.Sunday;
                        if (!weekend && !(cal2 == withHolidays && testHolidays.Contains(day))) expected++;
                    }
                    windows++;
                    if (cal2.NumberOfBusinessDays(from, to) != expected) wrong++;
                }
            }
        }
        Check(wrong == 0, "business-day count matches a C# day-by-day count in " + windows + " windows");

        int jump = 0;
        for (int n = -60; n <= 60; n++)
        {
            var from = D(2026, 3, 1);
            var got = withHolidays.AddBusinessDays(from, n);
            int step = n < 0 ? -1 : 1, left = Math.Abs(n);
            var cur = from;
            while (left > 0)
            {
                cur = cur.AddDays(step);
                if (withHolidays.IsBusinessDay(cur)) left--;
            }
            if (got != cur) jump++;
        }
        Check(jump == 0, "AddBusinessDays matches a day-by-day walk for n = -60..60");
        Check(
            cal.NumberOfBusinessDays(D(2027, 1, 4), D(2026, 12, 21)) == -cal.NumberOfBusinessDays(D(2026, 12, 21), D(2027, 1, 4)),
            "reversed count is negated");

        // Combined calendars
        var sunday = new CalendarSingle(Weekend.Sunday);
        var seq = new CalendarSequence(new List<Calendar?> { cal, sunday });
        var uni = new CalendarUnion(new List<Calendar?> { cal, sunday });
        Check(seq.Calendars().Count == 2, "sequence keeps its members");
        Check(!seq.IsBusinessDay(D(2026, 12, 26)) && uni.IsBusinessDay(D(2026, 12, 26)), "Saturday: sequence closed, union open");
        Check(!uni.IsBusinessDay(D(2026, 12, 27)), "Sunday closed in both: union closed");

        // Registry and text conventions
        CalendarRegistry.RegisterCalendar("CSHARPCHK", cal);
        Check(CalendarRegistry.IsRegistered("CSHARPCHK"), "calendar registered");
        var conv = BusinessDayConvention.FromString("MODFOLLOWING,CSHARPCHK")!;
        Check(conv.Adjust(D(2026, 12, 25)) == D(2026, 12, 28), "MODFOLLOWING,CSHARPCHK moves Christmas to Monday");
        Check(conv.ToString() == "MODFOLLOWING,CSHARPCHK", "convention text round-trips");
        Check(CalendarRegistry.FromString("CSHARPCHK+CSHARPCHK") is CalendarSequence, "registry builds a sequence");
        CalendarRegistry.UnregisterCalendar("CSHARPCHK");
        Check(!CalendarRegistry.IsRegistered("CSHARPCHK"), "calendar unregistered");

        // Day counts, and BUS/252 equality by content
        var act = new DayCountFraction(DayCountFractionType.Act360);
        Check(Math.Abs(act.Fraction(D(2026, 1, 1), D(2026, 7, 1)) - 181.0 / 360.0) < 1e-12, "ACT/360 fraction");
        Check(act.Equals(DayCountFraction.FromString("ACT/360")), "ACT/360 equals its text form");
        Check(act.ToString() == "ACT/360", "name is ACT/360");
        var copyOfCal = new CalendarSingle(Weekend.SaturdaySunday, holidays);
        var bus = new DayCountFraction(DayCountFractionType.Bus252, cal);
        var busCopy = new DayCountFraction(DayCountFractionType.Bus252, copyOfCal);
        Check(bus.Equals(busCopy) && bus.GetHashCode() == busCopy.GetHashCode(), "BUS/252 with a content-equal calendar is equal, same hash");
        Check(!bus.Equals(new DayCountFraction(DayCountFractionType.Bus252, plain)), "BUS/252 with different holidays is not equal");
        Check(!bus.Equals(act), "BUS/252 differs from ACT/360");

        // Errors map to .NET exceptions
        var bad = Thrown(() => DayCountFraction.FromString("NOPE/999"));
        Check(bad != null, "unknown day count name throws: " + bad?.GetType().Name);
        bad = Thrown(() => new DayCountFraction(DayCountFractionType.Bus252));
        Check(bad != null, "BUS/252 without a calendar throws: " + bad?.GetType().Name);
        bad = Thrown(() => BusinessDayConvention.FromString("FOLLOWING,UNREGISTERED_X"));
        Check(bad != null, "unregistered calendar in text throws: " + bad?.GetType().Name);

        // The C++ side calls back into C#
        var mine = new NextDay();
        Check(mine.Adjust(D(2026, 2, 10)) == D(2026, 2, 11), "a C# convention runs");
        var holidayList = cal.Dates();
        holidayList.Add(D(2027, 5, 1));
        Check(cal.Dates().SequenceEqual(holidays), "calendar holidays unchanged after touching the returned list");

        Console.WriteLine("ALL " + checks + " CHECKS PASSED");
        return 0;
    }
}
