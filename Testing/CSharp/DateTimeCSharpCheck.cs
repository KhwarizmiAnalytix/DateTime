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

    /// <summary>A calendar written in C#: the C++ side calls back into it.</summary>
    sealed class EveryDay : Calendar
    {
        public override DateOnly? AddBusinessDays(DateOnly? from, int numberOfBusinessDays) => from!.Value.AddDays(numberOfBusinessDays);
        public override bool IsBusinessDay(DateOnly? date) => true;
        public override DateOnly? NextBusinessDay(DateOnly? date) => date;
        public override DateOnly? PreviousBusinessDay(DateOnly? date) => date;
        public override int NumberOfBusinessDays(DateOnly? fromDate, DateOnly? toDate) => toDate!.Value.DayNumber - fromDate!.Value.DayNumber;
        public override bool IsWeekend(DateOnly? date) => false;
        public override bool HasWeekends() => false;
        public override bool HasHolidays() => false;
    }

    public static int Main()
    {
        Check(MarketTenor.FromString("DEC27").ToString() == "Z27", "futures alias");
        Check(MarketTenor.FromString("BOCT").MonthBoundary(2027) == D(2027, 10, 1), "named month");
        Check(Thrown(() => MarketTenor.FromString("BOCT27")) != null, "reject fixed date as tenor");
        Check(Thrown(() => MarketTenor.FromString("OCT")) != null, "reject bare month");

        var holidays = Days(D(2026, 12, 25), D(2027, 1, 1));
        var cal = Calendar.FromHolidays(Weekend.SaturdaySunday, holidays)!;
        Check(cal.HasHolidays() && cal.HasWeekends(), "has weekends and holidays");
        Check(!cal.IsBusinessDay(D(2026, 12, 25)), "Christmas is not a business day");
        Check(!cal.IsBusinessDay(D(2026, 12, 26)), "Saturday is not a business day");
        Check(cal.IsBusinessDay(D(2026, 12, 24)), "Dec 24 is a business day");
        Check(cal.NextBusinessDay(D(2026, 12, 25)) == D(2026, 12, 28), "next business day skips holiday and weekend");
        Check(cal.PreviousBusinessDay(D(2027, 1, 1)) == D(2026, 12, 31), "previous business day");
        Check(cal.AddBusinessDays(D(2026, 12, 24), 1) == D(2026, 12, 28), "add 1 business day");
        Check(cal.AddBusinessDays(D(2026, 12, 28), -1) == D(2026, 12, 24), "subtract 1 business day");

        // Counts against a day-by-day count in C#, over many windows.
        var plain = Calendar.FromHolidays(Weekend.SaturdaySunday)!;
        var testHolidays = new List<DateOnly>
        {
            D(2026, 1, 1), D(2026, 4, 3), D(2026, 4, 6), D(2026, 5, 25), D(2026, 7, 4), D(2026, 8, 31),
            D(2026, 12, 24), D(2026, 12, 25), D(2026, 12, 28), D(2026, 12, 29), D(2026, 12, 30), D(2026, 12, 31),
            D(2027, 1, 1), D(2027, 1, 4), D(2027, 3, 26), D(2027, 3, 27),
        };
        var withHolidays = Calendar.FromHolidays(Weekend.SaturdaySunday, testHolidays.Select(d => (DateOnly?)d).ToList())!;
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

        // Registered and combined calendars: Calendar is the only calendar class
        var assembly = typeof(Calendar).Assembly;
        foreach (var hidden in new[] { "CalendarSingle", "CalendarSequence", "CalendarUnion", "CalendarRegistry",
                     "CalendarDates", "CalendarGenerator", "BusinessDayConventionFromConvention", "DayCountFractionType" })
            Check(assembly.GetType("Khwarizmi.Datetime." + hidden) == null, hidden + " is not bound");
        Calendar.RegisterCalendar("CSHARPCHK", cal);
        Calendar.RegisterCalendar("SUNDAYS", Calendar.FromHolidays(Weekend.Sunday));
        Check(Calendar.IsRegistered("CSHARPCHK"), "calendar registered");
        var seq = Calendar.FromString("CSHARPCHK+SUNDAYS")!;
        var uni = Calendar.FromString("CSHARPCHK~SUNDAYS")!;
        Check(!seq.IsBusinessDay(D(2026, 12, 26)) && uni.IsBusinessDay(D(2026, 12, 26)), "Saturday: sequence closed, union open");
        Check(!uni.IsBusinessDay(D(2026, 12, 27)), "Sunday closed in both: union closed");
        var conv = new BusinessDayConvention("MODFOLLOWING,CSHARPCHK");
        Check(conv.Adjust(D(2026, 12, 25)) == D(2026, 12, 28), "MODFOLLOWING,CSHARPCHK moves Christmas to Monday");
        Check(conv.ToString() == "MODFOLLOWING,CSHARPCHK", "convention text round-trips");
        Check(BusinessDayConvention.FromString("MODFOLLOWING,CSHARPCHK")!.Adjust(D(2026, 12, 25)) == D(2026, 12, 28),
            "FromString builds the same convention");
        Calendar.UnregisterCalendar("CSHARPCHK");
        Calendar.UnregisterCalendar("SUNDAYS");
        Check(!Calendar.IsRegistered("CSHARPCHK"), "calendar unregistered");

        // Day counts, made from their text, and BUS/252 equality by content
        var act = new DayCountFraction("ACT/360");
        Check(Math.Abs(act.Fraction(D(2026, 1, 1), D(2026, 7, 1)) - 181.0 / 360.0) < 1e-12, "ACT/360 fraction");
        Check(act.Equals(DayCountFraction.FromString("ACT/360")), "ACT/360 equals its text form");
        Check(act.ToString() == "ACT/360", "name is ACT/360");
        var copyOfCal = Calendar.FromHolidays(Weekend.SaturdaySunday, holidays);
        Calendar.RegisterCalendar("DCF_CAL", cal);
        Calendar.RegisterCalendar("DCF_COPY", copyOfCal);
        Calendar.RegisterCalendar("DCF_PLAIN", plain);
        var bus = new DayCountFraction("BUS/252,DCF_CAL");
        var busCopy = new DayCountFraction("BUS/252,DCF_COPY");
        Check(bus.ToString() == "BUS/252,DCF_CAL", "the text gives the day count and its calendar");
        Check(bus.Equals(DayCountFraction.FromString(bus.ToString())), "BUS/252 reads back from its text");
        Check(bus.Equals(busCopy) && bus.GetHashCode() == busCopy.GetHashCode(), "BUS/252 with a content-equal calendar is equal, same hash");
        Check(!bus.Equals(new DayCountFraction("BUS/252,DCF_PLAIN")), "BUS/252 with different holidays is not equal");
        Check(!bus.Equals(act), "BUS/252 differs from ACT/360");
        Calendar.UnregisterCalendar("DCF_CAL");
        Calendar.UnregisterCalendar("DCF_COPY");
        Calendar.UnregisterCalendar("DCF_PLAIN");

        // Errors map to .NET exceptions
        var bad = Thrown(() => DayCountFraction.FromString("NOPE/999"));
        Check(bad != null, "unknown day count name throws: " + bad?.GetType().Name);
        bad = Thrown(() => new DayCountFraction("BUS/252"));
        Check(bad != null, "BUS/252 without a calendar throws: " + bad?.GetType().Name);
        bad = Thrown(() => new BusinessDayConvention("FOLLOWING,UNREGISTERED_X"));
        Check(bad is ArgumentException, "unregistered calendar in text throws: " + bad?.GetType().Name);
        bad = Thrown(() => Calendar.FromString("UNREGISTERED_X"));
        Check(bad is ArgumentException, "unregistered calendar name throws: " + bad?.GetType().Name);

        // The C++ side calls back into C#
        Calendar.RegisterCalendar("EVERY_DAY", new EveryDay());
        try
        {
            Check(new BusinessDayConvention("FOLLOWING,EVERY_DAY").Adjust(D(2026, 12, 26)) == D(2026, 12, 26), "a C# calendar decides");
            Check(Calendar.FromString("EVERY_DAY+EVERY_DAY")!.IsBusinessDay(D(2026, 12, 26)), "C++ combines C# calendars");
        }
        finally { Calendar.UnregisterCalendar("EVERY_DAY"); }

        Console.WriteLine("ALL " + checks + " CHECKS PASSED");
        return 0;
    }
}
