// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

using System;
using System.Collections.Generic;
using System.Linq;
using Khwarizmi.Datetime;
using Kind = Khwarizmi.Datetime.BusinessDayConventionType;

/// <summary>
/// Every business day convention named by an enum, through the C# binding: ctest runs it as
/// DateTime.bindings.csharp.BusinessDayConventionCSharpCheck. BusinessDayConventionType lists the
/// conventions and BusinessDayConventionFromConvention applies one to a calendar. Text names them as
/// well, but only with a calendar registered under a name; the enum takes the calendar object itself.
/// Every expected date comes from System.DateOnly, never from the library, and every day of two years
/// is adjusted by every convention.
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

    static readonly Dictionary<Kind, Func<DateOnly, DateOnly>> Reference = new()
    {
        [Kind.Unadjusted] = d => d,
        [Kind.Following] = Following,
        [Kind.Preceding] = Preceding,
        [Kind.ModifiedFollowing] = ModFollowing,
        [Kind.ModifiedPreceding] = ModPreceding,
        [Kind.NearestFollowing] = NearestFollowing,
        [Kind.NearestPreceding] = NearestPreceding,
        [Kind.LastDay] = MonthEnd,
        [Kind.FirstDay] = MonthStart,
        [Kind.LastBusinessDay] = LastBusinessDay,
        [Kind.FirstBusinessDay] = FirstBusinessDay,
        [Kind.Imm] = Imm,
        [Kind.ImmCds] = ImmCds,
        [Kind.Immaud] = ImmAud,
        [Kind.Immnzd] = ImmNzd,
        [Kind.Frn] = ModFollowing,
        [Kind.Sfe] = Sfe,
        [Kind.Tbill] = Tbill,
        [Kind.ModifiedFollowingBiMonthly] = BiMonthly,
    };

    static readonly HashSet<Kind> NeedsCalendar = new()
    {
        Kind.Following, Kind.Preceding, Kind.ModifiedFollowing, Kind.ModifiedPreceding, Kind.NearestFollowing,
        Kind.NearestPreceding, Kind.LastBusinessDay, Kind.FirstBusinessDay, Kind.Frn, Kind.Tbill,
        Kind.ModifiedFollowingBiMonthly,
    };

    /// <summary>
    /// The conventions that text names, with the text. IMMCAD and IMMAUD are left out: text takes their
    /// calendars from the registry, under the names GBLO, CATO, CAMO and AUSY.
    /// </summary>
    static readonly Dictionary<Kind, string> Text = new()
    {
        [Kind.Unadjusted] = "NONE",
        [Kind.Following] = "FOLLOWING," + Cal,
        [Kind.Preceding] = "PRECEDING," + Cal,
        [Kind.ModifiedFollowing] = "MODFOLLOWING," + Cal,
        [Kind.ModifiedPreceding] = "MODPRECEDING," + Cal,
        [Kind.NearestFollowing] = "NEAREST_FOLLOWING," + Cal,
        [Kind.NearestPreceding] = "NEAREST_PRECEDING," + Cal,
        [Kind.LastDay] = "EOM",
        [Kind.FirstDay] = "FIRST_DAY",
        [Kind.LastBusinessDay] = "LAST_BUSINESS_DAY," + Cal,
        [Kind.FirstBusinessDay] = "FIRST_BUSINESS_DAY," + Cal,
        [Kind.ModifiedFollowingBiMonthly] = "MODIFIED_FOLLOWING_BI_MONTHLY," + Cal,
        [Kind.Sfe] = "SFE",
        [Kind.Tbill] = "TBILL," + Cal,
        [Kind.Imm] = "IMM",
        [Kind.ImmCds] = "IMM_CDS",
        [Kind.Immnzd] = "IMMNZD",
        [Kind.Frn] = "FRN," + Cal,
    };

    static CalendarSingle Closed() => new CalendarSingle(Weekend.SaturdaySunday, Days(Holidays));

    static BusinessDayConventionFromConvention Make(Kind kind) => new BusinessDayConventionFromConvention(kind, Closed());

    static DateOnly Adjusted(BusinessDayConvention c, DateOnly d) => c.Adjust(d)!.Value;
    static DateOnly Rolled(BusinessDayConvention c, DateOnly d, string tenor) => c.Roll(d, tenor)!.Value;

    // ---- the enum ----

    static void TestTheEnum()
    {
        var expected = new[]
        {
            "Unadjusted", "Following", "Preceding", "ModifiedFollowing", "ModifiedPreceding", "NearestFollowing",
            "NearestPreceding", "LastDay", "FirstDay", "LastBusinessDay", "FirstBusinessDay", "Imm", "Immcad",
            "ImmCds", "Immaud", "Immnzd", "Frn", "Sfe", "Tbill", "ModifiedFollowingBiMonthly",
        };
        var found = Enum.GetValues<Kind>().Where(k => k != Kind.Invalid).OrderBy(k => (int)k).Select(k => k.ToString());
        Check(found.SequenceEqual(expected), "the enum lists every convention in order: " + string.Join(",", found));
        for (int i = 0; i < expected.Length; i++)
            Check((int)Enum.Parse<Kind>(expected[i]) == i, expected[i] + " is " + i);
        Check((int)Kind.Invalid == -1, "Invalid is -1");
        foreach (var kind in Enum.GetValues<Kind>().Where(k => k != Kind.Invalid))
            Check(BusinessDayConventionFromConvention.RequiresCalendar(kind) == NeedsCalendar.Contains(kind),
                kind + " needs a calendar: " + NeedsCalendar.Contains(kind));
        Check(!BusinessDayConventionFromConvention.RequiresCalendar(Kind.Immcad), "Immcad needs none");
    }

    // ---- construction ----

    static void TestConstruction()
    {
        var plain = new BusinessDayConventionFromConvention();
        Check(plain.Convention() == Kind.Unadjusted, "default is unadjusted");
        Check(Adjusted(plain, D(2026, 8, 31)) == D(2026, 8, 31), "unadjusted leaves a holiday");
        Check(Adjusted(plain, D(2026, 8, 30)) == D(2026, 8, 30), "unadjusted leaves a Sunday");
        Check(Adjusted(new BusinessDayConventionFromConvention(Kind.LastDay), D(2026, 2, 3)) == D(2026, 2, 28),
            "a convention without a calendar");

        var follow = Make(Kind.Following);
        BusinessDayConvention asBase = follow;
        Check(asBase.Adjust(D(2026, 8, 31)) == D(2026, 9, 1), "it is a business day convention");
        Check(follow.Convention() == Kind.Following, "Convention() reads back");

        foreach (var kind in NeedsCalendar)
        {
            Throws<ArgumentException>(() => new BusinessDayConventionFromConvention(kind), kind + " without a calendar");
            Throws<ArgumentException>(() => new BusinessDayConventionFromConvention(kind, null), kind + " with null");
        }
        Throws<ArgumentException>(() => new BusinessDayConventionFromConvention(Kind.Invalid), "Invalid");
        Throws<ArgumentException>(() => new BusinessDayConventionFromConvention(Kind.Invalid, Closed()), "Invalid with a calendar");

        var union = new CalendarUnion(new List<Calendar?> { new CalendarSingle(Weekend.SaturdaySunday, Days(new[] { D(2026, 8, 31) })) });
        Check(Adjusted(new BusinessDayConventionFromConvention(Kind.Following, union), D(2026, 8, 31)) == D(2026, 9, 1),
            "any kind of calendar works");
    }

    // ---- what each convention does, on every day of two years ----

    static void TestAdjust()
    {
        foreach (var (kind, expected) in Reference)
        {
            var c = Make(kind);
            Check(c.Convention() == kind, kind + " reads back");
            foreach (var day in AllDays)
            {
                var got = Adjusted(c, day);
                Check(got == expected(day), kind + " adjusts " + day + " to " + expected(day) + " (got " + got + ")");
            }
        }
        foreach (var kind in new[] { Kind.Unadjusted, Kind.LastDay, Kind.FirstDay, Kind.Imm, Kind.ImmCds, Kind.Immnzd, Kind.Sfe })
        {
            var with = Make(kind);
            var without = new BusinessDayConventionFromConvention(kind);
            foreach (var day in AllDays)
                Check(Adjusted(with, day) == Adjusted(without, day), kind + " ignores an unneeded calendar on " + day);
        }
        var cad = new BusinessDayConventionFromConvention(Kind.Immcad);
        var cadWithCalendar = Make(Kind.Immcad);
        foreach (var day in AllDays)
        {
            Check(Adjusted(cad, day) == TwoWeekdaysBefore(Imm(day)), "Immcad on " + day);
            Check(Adjusted(cadWithCalendar, day) == Preceding(TwoWeekdaysBefore(Imm(day))), "Immcad with a calendar on " + day);
        }
    }

    static void TestTheCasesTheRulesExistFor()
    {
        var holiday = D(2026, 8, 31);
        var saturday = D(2026, 8, 29);
        Check(Adjusted(Make(Kind.Following), saturday) == D(2026, 9, 1), "following");
        Check(Adjusted(Make(Kind.ModifiedFollowing), saturday) == D(2026, 8, 28), "modified following");
        Check(Adjusted(Make(Kind.Frn), holiday) == D(2026, 8, 28), "FRN");
        Check(Adjusted(Make(Kind.Preceding), holiday) == D(2026, 8, 28), "preceding");
        Check(Adjusted(Make(Kind.ModifiedPreceding), D(2026, 8, 1)) == D(2026, 8, 3), "modified preceding");
        Check(Adjusted(Make(Kind.NearestPreceding), holiday) == D(2026, 9, 1), "nearest preceding");
        Check(Adjusted(Make(Kind.LastBusinessDay), D(2026, 8, 3)) == D(2026, 8, 28), "last business day");
        Check(Adjusted(Make(Kind.FirstBusinessDay), D(2026, 8, 20)) == D(2026, 8, 3), "first business day");
        Check(Adjusted(Make(Kind.Sfe), D(2026, 8, 3)) == D(2026, 8, 14), "Sfe: second Friday");
        // Monday 25 May is a holiday: the bill is on Tuesday
        Check(Adjusted(Make(Kind.Tbill), D(2026, 5, 27)) == D(2026, 5, 26), "Tbill after a Monday holiday");
        Check(Adjusted(Make(Kind.Tbill), D(2026, 5, 22)) == D(2026, 5, 18), "Tbill on a Monday");
        Check(Adjusted(Make(Kind.Tbill), D(2026, 5, 6)) == D(2026, 5, 4), "Tbill");
        // 15 May is a holiday: Monday 18 May would leave the first half of the month
        Check(Adjusted(Make(Kind.ModifiedFollowingBiMonthly), D(2026, 5, 15)) == D(2026, 5, 14), "bi-monthly");
        Check(Adjusted(Make(Kind.Immnzd), D(2026, 9, 1)) == D(2026, 9, 16), "Immnzd: the 9th is a Wednesday");
    }

    static void TestTextAndEnumAgree()
    {
        foreach (var (kind, text) in Text)
        {
            var fromText = BusinessDayConvention.FromString(text)!;
            var fromEnum = Make(kind);
            foreach (var day in AllDays)
                Check(Adjusted(fromText, day) == Adjusted(fromEnum, day), text + " and " + kind + " agree on " + day);
        }
    }

    // ---- tenors: roll, next, previous, advance ----

    static void TestRoll()
    {
        var kinds = new Dictionary<Kind, Func<DateOnly, DateOnly>>
        {
            [Kind.Following] = Following,
            [Kind.Preceding] = Preceding,
            [Kind.ModifiedFollowing] = ModFollowing,
            [Kind.NearestFollowing] = NearestFollowing,
        };
        var months = new Dictionary<string, int> { ["1M"] = 1, ["3M"] = 3, ["-2M"] = -2, ["1Y"] = 12, ["-1Y"] = -12 };
        foreach (var (kind, adjust) in kinds)
        {
            var c = Make(kind);
            for (int i = 0; i < AllDays.Count; i += 7)
                foreach (var (text, count) in months)
                    Check(Rolled(c, AllDays[i], text) == adjust(AllDays[i].AddMonths(count)), kind + " rolls " + AllDays[i] + " by " + text);
        }
        var following = Make(Kind.Following);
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
        var cds = new BusinessDayConventionFromConvention(Kind.ImmCds);
        Check(cds.Roll(D(2027, 1, 1), new MarketTenor("1IM")) == cds.Roll(D(2027, 1, 1), "1M"), "ImmCds rolls 1IM as 1M");
        foreach (var text in new[] { "3Q", "M", "1.5M", "x", "1M " })
            Throws<ArgumentException>(() => following.Roll(D(2026, 1, 1), text), "tenor '" + text + "'");
    }

    static void TestFrn()
    {
        var frn = Make(Kind.Frn);
        var mf = Make(Kind.ModifiedFollowing);
        var start = D(2026, 4, 30);  // the last business day of April
        Check(Rolled(frn, start, "1M") == D(2026, 5, 29), "FRN 1M");
        Check(Rolled(mf, start, "1M") == D(2026, 5, 29), "modified following 1M: 30 May is a Saturday");
        var june = D(2026, 5, 29);
        Check(Rolled(frn, june, "1M") == D(2026, 6, 30), "FRN keeps the last business day");
        Check(Rolled(mf, june, "1M") == D(2026, 6, 29), "modified following does not");
        Check(Rolled(frn, start, "4M") == D(2026, 8, 28), "FRN 4M");
        Check(Rolled(frn, start, "-1M") == D(2026, 3, 31), "FRN -1M");
        Check(Rolled(frn, start, "5D") == start.AddDays(5), "the month rule is for M and Y only");

        Check(frn.Next(start, "1M") == D(2026, 5, 29), "next");
        Check(frn.Next(D(2026, 5, 29), "1M") == D(2026, 6, 30), "next again");
        Check(frn.Next(D(2026, 6, 30), "3M") == D(2026, 9, 30), "next 3M");
        Check(frn.Previous(D(2026, 6, 30), "1M") == D(2026, 5, 29), "previous");
        Check(frn.Previous(D(2026, 5, 29), "1M") == D(2026, 4, 30), "previous again");
        Check(frn.Advance(start, "1M") == frn.Next(start, "1M"), "advance forward");
        Check(frn.Advance(D(2026, 6, 30), "-1M") == frn.Previous(D(2026, 6, 30), "1M"), "advance back");
        var day = start;
        for (int month = 5; month <= 10; month++)
        {
            day = frn.Next(day, "1M")!.Value;
            Check(day == LastBusinessDay(D(2026, month, 1)), "the chain ends month " + month + " on its last business day");
        }

        var sfe = Make(Kind.Sfe);
        Check(sfe.Next(D(2026, 8, 14), "1W") == D(2026, 9, 11), "Sfe next by a week");
        Check(sfe.Next(D(2026, 8, 14), "1M") == D(2026, 9, 11), "Sfe next by a month");
        Check(sfe.Previous(D(2026, 8, 14), "1M") == D(2026, 7, 10), "Sfe previous");

        foreach (var text in new[] { "0D", "0M", "-1M", "3B", "-3B" })
            Throws<ArgumentException>(() => frn.Next(start, text), "next " + text);
        foreach (var text in new[] { "0D", "0M" })
            Throws<ArgumentException>(() => frn.Previous(start, text), "previous " + text);
        Throws<ArgumentException>(() => frn.Advance(start, "0M"), "advance by nothing");

        var cds = Make(Kind.ImmCds);
        Check(cds.Next(D(2026, 3, 20), "3M") == D(2026, 6, 20), "ImmCds next");
        Throws<ArgumentException>(() => cds.Previous(D(2026, 6, 20), "1M"), "ImmCds only moves forward");
    }

    static void TestTheConventionKeepsItsCalendar()
    {
        var c = MakeWithShortLivedCalendar();
        GC.Collect();
        GC.WaitForPendingFinalizers();
        Check(Adjusted(c, D(2026, 8, 31)) == D(2026, 9, 1), "the calendar outlives its variable");
    }

    static BusinessDayConventionFromConvention MakeWithShortLivedCalendar() =>
        new BusinessDayConventionFromConvention(Kind.Following, new CalendarSingle(Weekend.SaturdaySunday, Days(new[] { D(2026, 8, 31) })));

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
        Check(Adjusted(new BusinessDayConventionFromConvention(Kind.Following, new Wednesdays()), D(2026, 8, 31)) == D(2026, 9, 2),
            "following on a C# calendar");
        Check(Adjusted(new BusinessDayConventionFromConvention(Kind.Preceding, new Wednesdays()), D(2026, 8, 31)) == D(2026, 8, 26),
            "preceding on a C# calendar");
    }

    public static int Main()
    {
        CalendarRegistry.RegisterCalendar(Cal, Closed());
        try
        {
            TestTheEnum();
            TestConstruction();
            TestAdjust();
            TestTheCasesTheRulesExistFor();
            TestTextAndEnumAgree();
            TestRoll();
            TestFrn();
            TestTheConventionKeepsItsCalendar();
            TestAScriptCalendarDecides();
        }
        finally { CalendarRegistry.UnregisterCalendar(Cal); }
        Console.WriteLine("ALL " + checks + " BUSINESS DAY CONVENTION CHECKS PASSED");
        return 0;
    }
}
