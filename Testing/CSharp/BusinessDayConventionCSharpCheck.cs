// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

using System;
using System.Collections.Generic;
using System.Linq;
using Khwarizmi.Datetime;

/// <summary>
/// Every business day convention, through the C# binding: ctest runs it as
/// DateTime.bindings.csharp.BusinessDayConventionCSharpCheck. C# sees one convention class: its
/// constructor reads the text of from_string ("FOLLOWING,GBLO"), with the calendar registered under
/// a name, and it offers Adjust and Roll. Every expected date comes from System.DateOnly, never from
/// the library, and every day of two years is adjusted by every convention.
/// </summary>
public static class BusinessDayConventionCSharpCheck
{
    static int checks;

    static void Check(bool ok, string what)
    {
        checks++;
        if (!ok) throw new Exception("check failed: " + what);
    }

    static DateOnly D(int y, int m, int day) => new DateOnly(y, m, day);

    static Exception? Thrown(Action action)
    {
        try { action(); } catch (Exception e) { return e; }
        return null;
    }

    static void Throws<T>(Action action, string what) where T : Exception
    {
        var e = Thrown(action);
        Check(e is T, what + " throws " + typeof(T).Name + " (got " + (e?.GetType().Name ?? "nothing") + ")");
    }

    static List<DateOnly?> Days(IEnumerable<DateOnly> days) => days.Select(d => (DateOnly?)d).ToList();

    // ---- the expected values: plain date arithmetic ----

    static readonly DateOnly[] Holidays =
    {
        D(2026, 2, 13), D(2026, 5, 15), D(2026, 5, 25), D(2026, 8, 31), D(2026, 12, 25), D(2026, 12, 28),
        D(2027, 1, 1), D(2027, 3, 26), D(2027, 6, 30),
    };
    const string Cal = "BDC_TEST";
    static readonly List<DateOnly> AllDays = Enumerable.Range(0, 730).Select(n => D(2026, 1, 1).AddDays(n)).ToList();

    static bool IsBusinessDay(DateOnly d) =>
        d.DayOfWeek != DayOfWeek.Saturday && d.DayOfWeek != DayOfWeek.Sunday && !Holidays.Contains(d);

    static DateOnly Step(DateOnly d, int direction)
    {
        d = d.AddDays(direction);
        while (!IsBusinessDay(d)) d = d.AddDays(direction);
        return d;
    }

    static DateOnly Following(DateOnly d) => IsBusinessDay(d) ? d : Step(d, 1);
    static DateOnly Preceding(DateOnly d) => IsBusinessDay(d) ? d : Step(d, -1);

    static DateOnly ModFollowing(DateOnly d)
    {
        var r = Following(d);
        return r.Month == d.Month ? r : Preceding(d);
    }

    static DateOnly ModPreceding(DateOnly d)
    {
        var r = Preceding(d);
        return r.Month == d.Month ? r : Following(d);
    }

    static DateOnly BiMonthly(DateOnly d)
    {
        var r = Following(d);
        return r.Month != d.Month || (d.Day <= 15 && r.Day > 15) ? Preceding(d) : r;
    }

    /// <summary>Strata NEAREST: Sunday and Monday move forward, every other weekday backward.</summary>
    static DateOnly NearestFollowing(DateOnly d)
    {
        if (IsBusinessDay(d)) return d;
        return d.DayOfWeek == DayOfWeek.Monday || d.DayOfWeek == DayOfWeek.Sunday ? Following(d) : Preceding(d);
    }

    /// <summary>The closest business day; the earlier one when two are equally close.</summary>
    static DateOnly NearestPreceding(DateOnly d)
    {
        if (IsBusinessDay(d)) return d;
        for (int k = 1; ; k++)
        {
            if (IsBusinessDay(d.AddDays(-k))) return d.AddDays(-k);
            if (IsBusinessDay(d.AddDays(k))) return d.AddDays(k);
        }
    }

    static DateOnly MonthStart(DateOnly d) => D(d.Year, d.Month, 1);
    static DateOnly MonthEnd(DateOnly d) => D(d.Year, d.Month, DateTime.DaysInMonth(d.Year, d.Month));
    static DateOnly LastBusinessDay(DateOnly d) => Preceding(MonthEnd(d));
    static DateOnly FirstBusinessDay(DateOnly d) => Following(MonthStart(d));

    /// <summary>The n-th (0-based) given weekday of the month of the day.</summary>
    static DateOnly WeekdayOf(DateOnly d, DayOfWeek weekday, int n)
    {
        var first = MonthStart(d);
        return first.AddDays(((int)weekday - (int)first.DayOfWeek + 7) % 7 + 7 * n);
    }

    static DateOnly Imm(DateOnly d) => WeekdayOf(d, DayOfWeek.Wednesday, 2);
    static DateOnly Sfe(DateOnly d) => WeekdayOf(d, DayOfWeek.Friday, 1);
    static DateOnly ImmAud(DateOnly d) => Step(Sfe(d), -1);

    /// <summary>The first Wednesday strictly after the 9th.</summary>
    static DateOnly ImmNzd(DateOnly d)
    {
        for (int n = 0; ; n++)
        {
            var w = WeekdayOf(d, DayOfWeek.Wednesday, n);
            if (w.Day > 9) return w;
        }
    }

    /// <summary>The first 20 March, June, September or December on or after the day.</summary>
    static DateOnly ImmCds(DateOnly d)
    {
        for (int year = d.Year; ; year++)
            foreach (int month in new[] { 3, 6, 9, 12 })
                if (D(year, month, 20) >= d) return D(year, month, 20);
    }

    /// <summary>The Monday of the ISO week, or the Tuesday when that Monday is a holiday.</summary>
    static DateOnly Tbill(DateOnly d)
    {
        var monday = d.AddDays(-(((int)d.DayOfWeek + 6) % 7));
        return IsBusinessDay(monday) ? monday : monday.AddDays(1);
    }

    /// <summary>Two London business days back; London is a plain weekend when it is not registered.</summary>
    static DateOnly TwoWeekdaysBefore(DateOnly d)
    {
        for (int i = 0; i < 2; i++)
        {
            d = d.AddDays(-1);
            while (d.DayOfWeek == DayOfWeek.Saturday || d.DayOfWeek == DayOfWeek.Sunday) d = d.AddDays(-1);
        }
        return d;
    }

    static readonly Dictionary<string, Func<DateOnly, DateOnly>> Reference = new()
    {
        ["UNADJUSTED"] = d => d,
        ["FOLLOWING"] = Following,
        ["PRECEDING"] = Preceding,
        ["MODIFIED_FOLLOWING"] = ModFollowing,
        ["MODIFIED_PRECEDING"] = ModPreceding,
        ["NEAREST_FOLLOWING"] = NearestFollowing,
        ["NEAREST_PRECEDING"] = NearestPreceding,
        ["LAST_DAY"] = MonthEnd,
        ["FIRST_DAY"] = MonthStart,
        ["LAST_BUSINESS_DAY"] = LastBusinessDay,
        ["FIRST_BUSINESS_DAY"] = FirstBusinessDay,
        ["IMM"] = Imm,
        ["IMM_CDS"] = ImmCds,
        ["IMMAUD"] = ImmAud,
        ["IMMNZD"] = ImmNzd,
        ["FRN"] = ModFollowing,
        ["SFE"] = Sfe,
        ["TBILL"] = Tbill,
        ["MODIFIED_FOLLOWING_BI_MONTHLY"] = BiMonthly,
    };

    static readonly HashSet<string> NeedsCalendar = new()
    {
        "FOLLOWING", "PRECEDING", "MODIFIED_FOLLOWING", "MODIFIED_PRECEDING", "NEAREST_FOLLOWING",
        "NEAREST_PRECEDING", "LAST_BUSINESS_DAY", "FIRST_BUSINESS_DAY", "FRN", "TBILL",
        "MODIFIED_FOLLOWING_BI_MONTHLY",
    };

    /// <summary>
    /// The text of each convention. IMMCAD is checked on its own: it reads GBLO, CATO and CAMO from the
    /// registry, and none of them is registered here. IMMAUD reads AUSY, which Main registers.
    /// </summary>
    static readonly Dictionary<string, string> Text = new()
    {
        ["UNADJUSTED"] = "NONE",
        ["FOLLOWING"] = "FOLLOWING," + Cal,
        ["PRECEDING"] = "PRECEDING," + Cal,
        ["MODIFIED_FOLLOWING"] = "MODFOLLOWING," + Cal,
        ["MODIFIED_PRECEDING"] = "MODPRECEDING," + Cal,
        ["NEAREST_FOLLOWING"] = "NEAREST_FOLLOWING," + Cal,
        ["NEAREST_PRECEDING"] = "NEAREST_PRECEDING," + Cal,
        ["LAST_DAY"] = "EOM",
        ["FIRST_DAY"] = "FIRST_DAY",
        ["LAST_BUSINESS_DAY"] = "LAST_BUSINESS_DAY," + Cal,
        ["FIRST_BUSINESS_DAY"] = "FIRST_BUSINESS_DAY," + Cal,
        ["MODIFIED_FOLLOWING_BI_MONTHLY"] = "MODIFIED_FOLLOWING_BI_MONTHLY," + Cal,
        ["SFE"] = "SFE",
        ["TBILL"] = "TBILL," + Cal,
        ["IMM"] = "IMM",
        ["IMM_CDS"] = "IMM_CDS",
        ["IMMNZD"] = "IMMNZD",
        ["FRN"] = "FRN," + Cal,
        ["IMMAUD"] = "IMMAUD",
    };

    static Calendar Closed() => Calendar.FromHolidays(Weekend.SaturdaySunday, Days(Holidays))!;

    static BusinessDayConvention Make(string name) => new BusinessDayConvention(Text[name]);

    static DateOnly Adjusted(BusinessDayConvention c, DateOnly d) => c.Adjust(d)!.Value;
    static DateOnly Rolled(BusinessDayConvention c, DateOnly d, string tenor) => c.Roll(d, tenor)!.Value;

    // ---- construction: the text of from_string ----

    static void TestOnlyTheConventionClassIsBound()
    {
        var assembly = typeof(BusinessDayConvention).Assembly;
        foreach (var hidden in new[] { "BusinessDayConventionFromConvention", "BusinessDayConventionType" })
            Check(assembly.GetType("Khwarizmi.Datetime." + hidden) == null, hidden + " is not bound");
        foreach (var method in typeof(BusinessDayConvention).GetMethods())
            Check(!new[] { "Next", "Previous", "Advance", "Convention" }.Contains(method.Name),
                "BusinessDayConvention has no " + method.Name);
        Check(Text.Keys.OrderBy(k => k).SequenceEqual(Reference.Keys.OrderBy(k => k)), "the text names every convention");
    }

    static void TestConstruction()
    {
        var follow = new BusinessDayConvention("FOLLOWING," + Cal);
        Check(follow.ToString() == "FOLLOWING," + Cal, "ToString gives the text back");
        Check(Adjusted(follow, D(2026, 8, 31)) == D(2026, 9, 1), "the constructor reads the text");
        var same = BusinessDayConvention.FromString("FOLLOWING," + Cal)!;
        foreach (var day in AllDays) Check(Adjusted(same, day) == Adjusted(follow, day), "FromString agrees on " + day);
        Check(Adjusted(new BusinessDayConvention("EOM"), D(2026, 2, 3)) == D(2026, 2, 28), "a convention without a calendar");

        foreach (var name in NeedsCalendar)
        {
            var bare = Text[name].Split(',')[0];
            Throws<ArgumentException>(() => new BusinessDayConvention(bare), bare + " without a calendar");
        }
        foreach (var text in new[] { "EOM," + Cal, "IMM," + Cal, "", "NOT_A_CONVENTION," + Cal, "FOLLOWING,NOT_REGISTERED" })
            Throws<ArgumentException>(() => new BusinessDayConvention(text), "'" + text + "'");

        Calendar.RegisterCalendar("H1", Calendar.FromHolidays(Weekend.SaturdaySunday, Days(new[] { D(2026, 8, 31) })));
        Calendar.RegisterCalendar("H2", Calendar.FromHolidays(Weekend.SaturdaySunday, Days(new[] { D(2026, 9, 1) })));
        try
        {
            Check(Adjusted(new BusinessDayConvention("FOLLOWING,H1+H2"), D(2026, 8, 31)) == D(2026, 9, 2),
                "a business day in both calendars");
            Check(Adjusted(new BusinessDayConvention("FOLLOWING,H1~H2"), D(2026, 8, 31)) == D(2026, 8, 31),
                "a business day in either calendar");
        }
        finally
        {
            Calendar.UnregisterCalendar("H1");
            Calendar.UnregisterCalendar("H2");
        }
    }

    // ---- what each convention does, on every day of two years ----

    static void TestAdjust()
    {
        foreach (var (name, expected) in Reference)
        {
            var c = Make(name);
            foreach (var day in AllDays)
            {
                var got = Adjusted(c, day);
                Check(got == expected(day), name + " adjusts " + day + " to " + expected(day) + " (got " + got + ")");
            }
        }
        var cad = new BusinessDayConvention("IMMCAD");
        foreach (var day in AllDays)
            Check(Adjusted(cad, day) == TwoWeekdaysBefore(Imm(day)), "IMMCAD on " + day);
    }

    static void TestTheCasesTheRulesExistFor()
    {
        var holiday = D(2026, 8, 31);
        var saturday = D(2026, 8, 29);
        Check(Adjusted(Make("FOLLOWING"), saturday) == D(2026, 9, 1), "following");
        Check(Adjusted(Make("MODIFIED_FOLLOWING"), saturday) == D(2026, 8, 28), "modified following");
        Check(Adjusted(Make("FRN"), holiday) == D(2026, 8, 28), "FRN");
        Check(Adjusted(Make("PRECEDING"), holiday) == D(2026, 8, 28), "preceding");
        Check(Adjusted(Make("MODIFIED_PRECEDING"), D(2026, 8, 1)) == D(2026, 8, 3), "modified preceding");
        Check(Adjusted(Make("NEAREST_PRECEDING"), holiday) == D(2026, 9, 1), "nearest preceding");
        Check(Adjusted(Make("LAST_BUSINESS_DAY"), D(2026, 8, 3)) == D(2026, 8, 28), "last business day");
        Check(Adjusted(Make("FIRST_BUSINESS_DAY"), D(2026, 8, 20)) == D(2026, 8, 3), "first business day");
        Check(Adjusted(Make("SFE"), D(2026, 8, 3)) == D(2026, 8, 14), "SFE: second Friday");
        // Monday 25 May is a holiday: the bill is on Tuesday
        Check(Adjusted(Make("TBILL"), D(2026, 5, 27)) == D(2026, 5, 26), "TBILL after a Monday holiday");
        Check(Adjusted(Make("TBILL"), D(2026, 5, 22)) == D(2026, 5, 18), "TBILL on a Monday");
        Check(Adjusted(Make("TBILL"), D(2026, 5, 6)) == D(2026, 5, 4), "TBILL");
        // 15 May is a holiday: Monday 18 May would leave the first half of the month
        Check(Adjusted(Make("MODIFIED_FOLLOWING_BI_MONTHLY"), D(2026, 5, 15)) == D(2026, 5, 14), "bi-monthly");
        Check(Adjusted(Make("IMMNZD"), D(2026, 9, 1)) == D(2026, 9, 16), "IMMNZD: the 9th is a Wednesday");
    }

    // ---- tenors: roll ----

    static void TestRoll()
    {
        var kinds = new Dictionary<string, Func<DateOnly, DateOnly>>
        {
            ["FOLLOWING"] = Following,
            ["PRECEDING"] = Preceding,
            ["MODIFIED_FOLLOWING"] = ModFollowing,
            ["NEAREST_FOLLOWING"] = NearestFollowing,
        };
        var months = new Dictionary<string, int> { ["1M"] = 1, ["3M"] = 3, ["-2M"] = -2, ["1Y"] = 12, ["-1Y"] = -12 };
        foreach (var (name, adjust) in kinds)
        {
            var c = Make(name);
            for (int i = 0; i < AllDays.Count; i += 7)
                foreach (var (text, count) in months)
                    Check(Rolled(c, AllDays[i], text) == adjust(AllDays[i].AddMonths(count)), name + " rolls " + AllDays[i] + " by " + text);
        }
        var following = Make("FOLLOWING");
        for (int i = 0; i < AllDays.Count; i += 5)
        {
            var day = AllDays[i];
            Check(Rolled(following, day, "0D") == Following(day), "0D adjusts " + day);
            Check(Rolled(following, day, "9D") == day.AddDays(9), "days are not adjusted");
            Check(Rolled(following, day, "2W") == Following(day.AddDays(14)), "2W from " + day);
            DateOnly forward = day, back = day;
            for (int n = 0; n < 3; n++) { forward = Step(forward, 1); back = Step(back, -1); }
            Check(Rolled(following, day, "3B") == forward, "3B from " + day);
            Check(Rolled(following, day, "-3B") == back, "-3B from " + day);
        }
        Check(following.Roll(D(2027, 1, 19), new MarketTenor("1IM")) == D(2027, 2, 17), "1IM");
        Check(following.Roll(D(2027, 1, 1), new MarketTenor("0IM")) == D(2027, 1, 20), "0IM");
        Check(following.Roll(D(2026, 1, 15), new MarketTenor("3M")) == following.Roll(D(2026, 1, 15), "3M"), "market tenor 3M");
        var cds = new BusinessDayConvention("IMM_CDS");
        Check(cds.Roll(D(2027, 1, 1), new MarketTenor("1IM")) == cds.Roll(D(2027, 1, 1), "1M"), "IMM_CDS rolls 1IM as 1M");
        foreach (var text in new[] { "3Q", "M", "1.5M", "x", "1M " })
            Throws<ArgumentException>(() => following.Roll(D(2026, 1, 1), text), "tenor '" + text + "'");
    }

    static void TestFrn()
    {
        var frn = Make("FRN");
        var mf = Make("MODIFIED_FOLLOWING");
        var start = D(2026, 4, 30);  // the last business day of April
        Check(Rolled(frn, start, "1M") == D(2026, 5, 29), "FRN 1M");
        Check(Rolled(mf, start, "1M") == D(2026, 5, 29), "modified following 1M: 30 May is a Saturday");
        var june = D(2026, 5, 29);
        Check(Rolled(frn, june, "1M") == D(2026, 6, 30), "FRN keeps the last business day");
        Check(Rolled(mf, june, "1M") == D(2026, 6, 29), "modified following does not");
        Check(Rolled(frn, start, "4M") == D(2026, 8, 28), "FRN 4M");
        Check(Rolled(frn, start, "-1M") == D(2026, 3, 31), "FRN -1M");
        Check(Rolled(frn, start, "5D") == start.AddDays(5), "the month rule is for M and Y only");
    }

    static void TestTheConventionKeepsItsCalendar()
    {
        Calendar.RegisterCalendar("KEPT", Calendar.FromHolidays(Weekend.SaturdaySunday, Days(new[] { D(2026, 8, 31) })));
        var c = new BusinessDayConvention("FOLLOWING,KEPT");
        Calendar.UnregisterCalendar("KEPT");
        GC.Collect();
        GC.WaitForPendingFinalizers();
        Check(Adjusted(c, D(2026, 8, 31)) == D(2026, 9, 1), "the calendar outlives its registration");
    }

    sealed class Wednesdays : Calendar
    {
        static DateOnly Move(DateOnly d, int direction)
        {
            d = d.AddDays(direction);
            while (d.DayOfWeek != DayOfWeek.Wednesday) d = d.AddDays(direction);
            return d;
        }

        public override DateOnly? AddBusinessDays(DateOnly? from, int numberOfBusinessDays) => throw new NotSupportedException();
        public override bool IsBusinessDay(DateOnly? date) => date!.Value.DayOfWeek == DayOfWeek.Wednesday;
        public override DateOnly? NextBusinessDay(DateOnly? date) => Move(date!.Value, 1);
        public override DateOnly? PreviousBusinessDay(DateOnly? date) => Move(date!.Value, -1);
        public override int NumberOfBusinessDays(DateOnly? fromDate, DateOnly? toDate) => throw new NotSupportedException();
        public override bool IsWeekend(DateOnly? date) => date!.Value.DayOfWeek != DayOfWeek.Wednesday;
        public override bool HasWeekends() => true;
        public override bool HasHolidays() => true;
    }

    static void TestAScriptCalendarDecides()
    {
        Calendar.RegisterCalendar("WEDNESDAYS", new Wednesdays());
        try
        {
            Check(Adjusted(new BusinessDayConvention("FOLLOWING,WEDNESDAYS"), D(2026, 8, 31)) == D(2026, 9, 2),
                "following on a C# calendar");
            Check(Adjusted(new BusinessDayConvention("PRECEDING,WEDNESDAYS"), D(2026, 8, 31)) == D(2026, 8, 26),
                "preceding on a C# calendar");
        }
        finally { Calendar.UnregisterCalendar("WEDNESDAYS"); }
    }

    public static int Main()
    {
        Calendar.RegisterCalendar(Cal, Closed());
        Calendar.RegisterCalendar("AUSY", Closed());  // read by IMMAUD
        try
        {
            TestOnlyTheConventionClassIsBound();
            TestConstruction();
            TestAdjust();
            TestTheCasesTheRulesExistFor();
            TestRoll();
            TestFrn();
            TestTheConventionKeepsItsCalendar();
            TestAScriptCalendarDecides();
        }
        finally
        {
            Calendar.UnregisterCalendar(Cal);
            Calendar.UnregisterCalendar("AUSY");
        }
        Console.WriteLine("ALL " + checks + " BUSINESS DAY CONVENTION CHECKS PASSED");
        return 0;
    }
}
