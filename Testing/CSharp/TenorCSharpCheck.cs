// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using Khwarizmi.Datetime;

/// <summary>
/// Every use of a tenor through the C# binding: ctest runs it as DateTime.bindings.csharp.TenorCSharpCheck.
/// A tenor is a value here: a string for a duration, a MarketTenor for every kind of label. The only
/// method that adds one to a date is BusinessDayConvention.Roll. The expected dates come from
/// System.DateOnly and plain arithmetic, never from the library.
/// </summary>
public static class TenorCSharpCheck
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

    static void Throws(Action action, string what) =>
        Check(Thrown(action) != null, what + " throws");

    // ---- the expected values: plain date arithmetic ----

    static readonly DateOnly[] Holidays = { D(2026, 12, 25), D(2026, 12, 28), D(2027, 1, 1), D(2027, 3, 26) };
    const string Cal = "TENOR_TEST";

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

    static bool IsLastBusinessDay(DateOnly d) => IsBusinessDay(d) && Step(d, 1).Month != d.Month;

    static DateOnly AddMonths(DateOnly d, int months) => d.AddMonths(months);

    static DateOnly BusinessDays(DateOnly d, int count)
    {
        for (int i = 0; i < Math.Abs(count); i++) d = Step(d, count > 0 ? 1 : -1);
        return d;
    }

    static readonly Dictionary<string, Func<DateOnly, DateOnly>> Adjust = new()
    {
        ["NONE"] = d => d,
        ["FOLLOWING," + Cal] = Following,
        ["PRECEDING," + Cal] = Preceding,
        ["MODFOLLOWING," + Cal] = ModFollowing,
        ["MODPRECEDING," + Cal] = ModPreceding,
        ["FRN," + Cal] = ModFollowing,
    };

    static DateOnly ExpectedRoll(string convention, DateOnly d, string label)
    {
        int count = int.Parse(label[..^1]);
        char unit = char.ToUpperInvariant(label[^1]);
        var adjust = Adjust[convention];
        if (count == 0) return adjust(d);
        if (unit == 'D') return d.AddDays(count);
        if (unit == 'B') return BusinessDays(d, count);
        if (unit == 'W') return adjust(d.AddDays(7 * count));
        int months = count * (unit == 'Y' ? 12 : 1);
        if (convention.StartsWith("FRN") && months > 0 && IsLastBusinessDay(d))
        {
            var target = AddMonths(d, months);
            return Preceding(new DateOnly(target.Year, target.Month, DateTime.DaysInMonth(target.Year, target.Month)));
        }
        return adjust(AddMonths(d, months));
    }

    static DateOnly ThirdWednesday(int year, int month)
    {
        var first = new DateOnly(year, month, 1);
        return first.AddDays((((int)DayOfWeek.Wednesday - (int)first.DayOfWeek) + 7) % 7 + 14);
    }

    static List<DateOnly?> Days(params DateOnly[] days) => days.Select(d => (DateOnly?)d).ToList();

    static BusinessDayConvention Convention(string text) => BusinessDayConvention.FromString(text)!;

    // ---- labels ----

    static readonly (string Text, MarketTenorKind Kind, string Canonical)[] Labels =
    {
        ("3M", MarketTenorKind.Duration, "3m"), ("3m", MarketTenorKind.Duration, "3m"),
        ("+3M", MarketTenorKind.Duration, "3m"), ("-3M", MarketTenorKind.Duration, "-3m"),
        ("0D", MarketTenorKind.Duration, "0d"), ("30d", MarketTenorKind.Duration, "30d"),
        ("5B", MarketTenorKind.Duration, "5b"), ("-2b", MarketTenorKind.Duration, "-2b"),
        ("2W", MarketTenorKind.Duration, "2w"), ("1Y", MarketTenorKind.Duration, "1y"),
        ("12M", MarketTenorKind.Duration, "12m"), ("007D", MarketTenorKind.Duration, "7d"),
        ("ON", MarketTenorKind.Settlement, "ON"), ("on", MarketTenorKind.Settlement, "ON"),
        ("O/N", MarketTenorKind.Settlement, "ON"), ("TN", MarketTenorKind.Settlement, "TN"),
        ("T/N", MarketTenorKind.Settlement, "TN"), ("SN", MarketTenorKind.Settlement, "SN"),
        ("s/n", MarketTenorKind.Settlement, "SN"), ("SPOT", MarketTenorKind.Settlement, "SPOT"),
        ("Spot", MarketTenorKind.Settlement, "SPOT"),
        ("0IM", MarketTenorKind.Imm, "0IM"), ("1IM", MarketTenorKind.Imm, "1IM"),
        ("+2im", MarketTenorKind.Imm, "2IM"), ("-1IM", MarketTenorKind.Imm, "-1IM"),
        ("12IM", MarketTenorKind.Imm, "12IM"),
        ("F26", MarketTenorKind.Future, "F26"), ("Z27", MarketTenorKind.Future, "Z27"),
        ("z27", MarketTenorKind.Future, "Z27"), ("DEC27", MarketTenorKind.Future, "Z27"),
        ("jan26", MarketTenorKind.Future, "F26"), ("H00", MarketTenorKind.Future, "H00"),
        ("Z99", MarketTenorKind.Future, "Z99"), ("OCT27", MarketTenorKind.Future, "V27"),
        ("BJAN", MarketTenorKind.NamedMonth, "BJAN"), ("EJAN", MarketTenorKind.NamedMonth, "EJAN"),
        ("bfeb", MarketTenorKind.NamedMonth, "BFEB"), ("EDEC", MarketTenorKind.NamedMonth, "EDEC"),
        ("1ECB", MarketTenorKind.PolicyMeeting, "1ECB"), ("3boe", MarketTenorKind.PolicyMeeting, "3BOE"),
        ("-1FOMC", MarketTenorKind.PolicyMeeting, "-1FOMC"), ("2RIKS", MarketTenorKind.PolicyMeeting, "2RIKS"),
        ("1CB[3]", MarketTenorKind.PolicyMeeting, "1BOE"),
    };

    static readonly string[] Invalid =
    {
        "", " ", "INVALID", "M", "D", "3", "3Q", "3 M", " 3M", "3M ", "1.5M", "1,5M", "--3M", "+-3M",
        "-+3M", "3MM", "M3", "x", "QUARTERLY", "ANNUAL", "2147483648D", "99999999999M", "-2147483649D",
        "2024-01-01", "20240101", "OCT", "BOCT27", "EOCT27", "BXXX", "EJANE", "Z7", "Z", "Z2027", "I27",
        "DEC7", "DEC2027", "0ECB", "ECB", "1XYZ", "1CB[]", "1CB[x]", "1CB[0]", "1CB[11]", "1CB[99]", "IM",
        "1.5IM", "-", "+", "ON1", "SPOTT", "S/T", "SS/N",
    };

    static void TestLabels()
    {
        foreach (var (text, kind, canonical) in Labels)
        {
            var label = new MarketTenor(text);
            Check(label.Kind() == kind, text + " is " + kind);
            Check(label.ToString() == canonical, text + " prints as " + canonical + " (got " + label + ")");
            Check(new MarketTenor(canonical).Equals(label), canonical + " means the same as " + text);
            Check(MarketTenor.FromString(text).Equals(label), "FromString " + text);
        }
        foreach (var text in Invalid) Throws<ArgumentException>(() => new MarketTenor(text), "label '" + text + "'");
        Check(Thrown(() => MarketTenor.FromString("3Q"))!.Message.Contains("'Q'"), "the error names the unit");

        const string codes = "FGHJKMNQUVXZ";
        string[] names = "JAN FEB MAR APR MAY JUN JUL AUG SEP OCT NOV DEC".Split(' ');
        for (int m = 1; m <= 12; m++)
        {
            foreach (int year in new[] { 2000, 2026, 2099 })
            {
                var label = new MarketTenor($"{codes[m - 1]}{year % 100:00}");
                Check(label.Kind() == MarketTenorKind.Future && label.Year() == year && label.Month() == m, "futures " + label);
                Check(label.Equals(new MarketTenor($"{names[m - 1]}{year % 100:00}")), "long form of " + label);
            }
            foreach (int year in new[] { 1, 1900, 2000, 2024, 2025, 2100, 9999 })
            {
                var days = DateTime.DaysInMonth(year, m);
                Check(new MarketTenor("B" + names[m - 1]).MonthBoundary(year) == D(year, m, 1), "B" + names[m - 1] + " " + year);
                Check(new MarketTenor("E" + names[m - 1]).MonthBoundary(year) == D(year, m, days), "E" + names[m - 1] + " " + year);
            }
        }
        Throws(() => new MarketTenor("Z100"), "year 2100 contract");
        Check(new MarketTenor("Z00").Year() == 2000 && new MarketTenor("Z99").Year() == 2099, "contract years 2000..2099");
    }

    static void TestEqualityAndHash()
    {
        foreach (var (a, b) in new[] { ("DEC27", "Z27"), ("3M", "+3m"), ("S/N", "SN"), ("2IM", "+2im") })
        {
            Check(new MarketTenor(a).Equals(new MarketTenor(b)), a + " equals " + b);
            Check(new MarketTenor(a).GetHashCode() == new MarketTenor(b).GetHashCode(), a + " hashes as " + b);
        }
        var texts = new[]
        {
            "3M", "6M", "3Y", "3B", "3D", "3W", "ON", "TN", "SN", "SPOT", "3IM", "Z27", "Z28", "H27", "BJAN", "EJAN",
            "BFEB", "1ECB", "2ECB", "1BOE", "-3M", "-3IM", "-1ECB",
        };
        var labels = texts.Select(t => new MarketTenor(t)).ToList();
        for (int i = 0; i < labels.Count; i++)
            for (int j = 0; j < labels.Count; j++)
                Check(labels[i].Equals(labels[j]) == (i == j), texts[i] + " against " + texts[j]);
        Check(labels.Select(l => l.GetHashCode()).Distinct().Count() == labels.Count, "all hashes differ");
        Check(new HashSet<MarketTenor>(labels).Count == labels.Count, "usable as set members");
        Check(!new MarketTenor("3M").Equals("3M"), "a label is not its text");
        Check(!new MarketTenor("12M").Equals(new MarketTenor("1Y")), "12M is not 1Y");
        Check(!new MarketTenor("7D").Equals(new MarketTenor("1W")), "7D is not 1W");
    }

    // ---- roll ----

    static readonly string[] Durations =
    {
        "0D", "1D", "2D", "3D", "10D", "-1D", "-3D", "-10D", "0W", "1W", "2W", "-1W", "-2W",
        "0M", "1M", "2M", "3M", "6M", "11M", "12M", "13M", "-1M", "-3M", "-12M",
        "0Y", "1Y", "2Y", "10Y", "-1Y", "-2Y", "1B", "2B", "3B", "5B", "-1B", "-2B", "-5B",
    };

    static IEnumerable<DateOnly> StartDates()
    {
        for (int i = 0; i < 80; i++) yield return D(2026, 11, 20).AddDays(i);
        yield return D(2024, 2, 28); yield return D(2024, 2, 29); yield return D(2024, 3, 31);
        yield return D(2023, 12, 31); yield return D(2026, 1, 31); yield return D(2026, 5, 31);
        yield return D(2026, 8, 31); yield return D(2026, 11, 30);
    }

    static void TestRollMatchesDateArithmetic()
    {
        foreach (var convention in Adjust.Keys)
        {
            var rule = Convention(convention);
            foreach (var start in StartDates())
                foreach (var label in Durations)
                {
                    if (label.EndsWith('B') && convention == "NONE") continue;
                    // FRN walks backwards through previous(): checked on its own below
                    if (convention.StartsWith("FRN") && label.StartsWith('-') && (label.EndsWith('M') || label.EndsWith('Y'))
                        && IsLastBusinessDay(start)) continue;
                    var expected = ExpectedRoll(convention, start, label);
                    Check(rule.Roll(start, label) == expected, $"{convention} {start} + {label}");
                    Check(rule.Roll(start, new MarketTenor(label)) == expected, $"{convention} {start} + market tenor {label}");
                }
        }

        var following = Convention("FOLLOWING," + Cal);
        Check(following.Roll(D(2026, 11, 13), "1m") == following.Roll(D(2026, 11, 13), "+1M")
            && following.Roll(D(2026, 11, 13), "01M") == following.Roll(D(2026, 11, 13), "1M"), "case and sign do not matter");
        Check(following.Roll(D(2026, 12, 24), "1D") == D(2026, 12, 25), "days are not adjusted");
        Check(following.Roll(D(2026, 12, 24), "1B") == D(2026, 12, 29), "business days skip holidays");
        Check(following.Roll(D(2026, 12, 25), "0D") == D(2026, 12, 29), "a zero tenor adjusts");
        Check(following.Roll(null, "1M") == null && following.Roll(null, new MarketTenor("1B")) == null, "an invalid date stays invalid");

        var none = Convention("NONE");
        foreach (var (start, label, expected) in new[]
        {
            (D(2026, 1, 31), "1M", D(2026, 2, 28)), (D(2024, 1, 31), "1M", D(2024, 2, 29)),
            (D(2026, 3, 31), "-1M", D(2026, 2, 28)), (D(2024, 2, 29), "1Y", D(2025, 2, 28)),
            (D(2024, 2, 29), "4Y", D(2028, 2, 29)), (D(2024, 2, 29), "-1Y", D(2023, 2, 28)),
            (D(2026, 8, 31), "6M", D(2027, 2, 28)), (D(2026, 12, 31), "1D", D(2027, 1, 1)),
            (D(2026, 1, 1), "-1D", D(2025, 12, 31)), (D(2000, 6, 15), "99Y", D(2099, 6, 15)),
        })
            Check(none.Roll(start, label) == expected, $"{start} + {label}");

        var frn = Convention("FRN," + Cal);
        Check(frn.Roll(D(2026, 11, 30), "1M") == D(2026, 12, 31), "FRN keeps the last business day");
        Check(frn.Roll(D(2026, 12, 31), "1M") == D(2027, 1, 29), "FRN: 31 Jan is a Sunday");
        Check(frn.Roll(D(2026, 12, 31), "2M") == D(2027, 2, 26), "FRN: 28 Feb is a Sunday");
        foreach (var start in StartDates())
            foreach (var label in new[] { "-1M", "-3M", "-1Y" })
                Check(IsBusinessDay(frn.Roll(start, label)!.Value), "FRN backwards " + start + " " + label);

        Check(Convention("EOM").Roll(D(2026, 1, 15), "1M") == D(2026, 2, 28), "EOM after a month");
        Check(Convention("EOM").Roll(D(2026, 1, 15), "2W") == D(2026, 1, 31), "EOM after weeks");
        Check(Convention("EOM").Roll(D(2026, 1, 15), "1D") == D(2026, 1, 16), "EOM leaves days alone");
    }

    static void TestRollErrors()
    {
        var none = Convention("NONE");
        foreach (var text in new[] { "3Q", "M", "1.5M", "1M ", "x", "+-3M", "2147483648D" })
            Check(Thrown(() => none.Roll(D(2026, 1, 1), text)) is ArgumentException e && e.Message.ToLowerInvariant().Contains("tenor"), "roll by '" + text + "'");
        foreach (var text in new[] { "", "INVALID" })
            Check(Thrown(() => none.Roll(D(2026, 1, 1), text)) is ArgumentException e && e.Message.Contains("invalid tenor"), "roll by empty '" + text + "'");
        foreach (var text in new[] { "ON", "TN", "SN", "SPOT", "Z27", "BJAN", "1ECB", "0IM" })
            Throws<ArgumentException>(() => none.Roll(D(2026, 1, 1), text), "roll by the label text " + text);
        foreach (var label in new[] { "1B", "-1B", "5B" })
        {
            Check(Thrown(() => none.Roll(D(2026, 1, 5), label)) is ArgumentException e && e.Message.Contains("alendar"), "no calendar for " + label);
            Check(Thrown(() => none.Roll(D(2026, 1, 5), new MarketTenor(label))) is ArgumentException f && f.Message.Contains("alendar"), "no calendar for market " + label);
        }
        none.Roll(D(2026, 1, 5), "5D");
        foreach (var label in new[] { "99999Y", "-99999Y", "1200000M" })
            Check(Thrown(() => none.Roll(D(2026, 1, 1), label)) is ArgumentException e && e.Message.Contains("year range"), "out of range " + label);
        Throws(() => none.Roll(D(9999, 12, 31), "1D"), "one day after 9999-12-31");
        Throws(() => none.Roll(D(9999, 12, 31), "1Y"), "one year after 9999-12-31");
        Check(none.Roll(D(9998, 12, 31), "1Y") == D(9999, 12, 31), "the last year");
        Throws(() => none.Roll(D(2026, 1, 1), "2147483647D"), "a date beyond DateOnly");

        foreach (var text in new[] { "ON", "TN", "SN", "SPOT", "Z27", "BJAN", "EDEC", "1ECB", "-2BOE" })
            foreach (var convention in new[] { "NONE", "FOLLOWING," + Cal, "IMM" })
                Check(Thrown(() => Convention(convention).Roll(D(2026, 1, 5), new MarketTenor(text))) is ArgumentException e
                    && e.Message.Contains("only durations and IMM"), convention + " rejects " + text);
    }

    static void TestImm()
    {
        foreach (var convention in new[] { "NONE", "FOLLOWING," + Cal, "MODFOLLOWING," + Cal, "PRECEDING," + Cal })
        {
            var rule = Convention(convention);
            foreach (var start in StartDates().Take(40))
                foreach (int n in new[] { -14, -5, -1, 0, 1, 2, 5, 14 })
                {
                    var target = AddMonths(start, n);
                    var expected = Adjust[convention](ThirdWednesday(target.Year, target.Month));
                    Check(rule.Roll(start, new MarketTenor($"{n}IM")) == expected, $"{convention} {start} {n}IM");
                }
        }
        foreach (var name in new[] { "IMM", "IMMAUD", "IMMCAD", "IMMNZD", "IMM_CDS" })
        {
            var rule = Convention(name);
            foreach (var start in new[] { D(2026, 1, 1), D(2026, 1, 31), D(2026, 12, 20), D(2024, 2, 29) })
                foreach (int n in new[] { -13, -3, -1, 0, 1, 2, 12, 25 })
                    Check(rule.Roll(start, new MarketTenor($"{n}IM")) == rule.Roll(start, $"{n}M"), $"{name} {start} {n}IM is {n}M");
        }
        var wednesday = ThirdWednesday(2027, 3);
        CalendarRegistry.RegisterCalendar("TENOR_IMM", new CalendarSingle(Weekend.SaturdaySunday, Days(wednesday)));
        try
        {
            Check(Convention("FOLLOWING,TENOR_IMM").Roll(D(2027, 2, 1), new MarketTenor("1IM")) == wednesday.AddDays(1), "a closed third Wednesday: following");
            Check(Convention("PRECEDING,TENOR_IMM").Roll(D(2027, 2, 1), new MarketTenor("1IM")) == wednesday.AddDays(-1), "a closed third Wednesday: preceding");
        }
        finally { CalendarRegistry.UnregisterCalendar("TENOR_IMM"); }
        Check(Convention("NONE").Roll(D(2027, 1, 31), new MarketTenor("0IM")) == D(2027, 1, 20), "0IM is this month's third Wednesday");
        Throws<ArgumentException>(() => Convention("NONE").Roll(null, new MarketTenor("1IM")), "an IMM offset from no date");
    }

    // ---- settlement, named months, meetings ----

    static DateOnly WeekdayStep(DateOnly d)
    {
        d = d.AddDays(1);
        while (d.DayOfWeek is DayOfWeek.Saturday or DayOfWeek.Sunday) d = d.AddDays(1);
        return d;
    }

    static DateOnly WeekdayAdvance(DateOnly d, int count)
    {
        for (int i = 0; i < count; i++) d = WeekdayStep(d);
        return d;
    }

    static void TestSettlement()
    {
        var weekdays = new CalendarSingle(Weekend.SaturdaySunday);
        foreach (int lag in new[] { 0, 1, 2, 3, 5 })
            for (int i = 0; i < 14; i++)
            {
                var trade = D(2027, 1, 4).AddDays(i);
                if (trade.DayOfWeek is DayOfWeek.Saturday or DayOfWeek.Sunday) continue;
                var on = new MarketTenor("ON");
                Check(on.SettlementStart(trade, weekdays, lag) == trade && on.SettlementEnd(trade, weekdays, lag) == WeekdayStep(trade), "ON " + trade);
                var tn = new MarketTenor("TN");
                Check(tn.SettlementStart(trade, weekdays, lag) == WeekdayStep(trade) && tn.SettlementEnd(trade, weekdays, lag) == WeekdayAdvance(trade, 2), "TN " + trade);
                var sn = new MarketTenor("SN");
                var spot = WeekdayAdvance(trade, lag);
                Check(sn.SettlementStart(trade, weekdays, lag) == spot && sn.SettlementEnd(trade, weekdays, lag) == WeekdayStep(spot), $"SN {trade} lag {lag}");
                Check(new MarketTenor("SPOT").SpotDate(trade, weekdays, lag) == spot, $"SPOT {trade} lag {lag}");
            }
        var closed = new CalendarSingle(Weekend.SaturdaySunday, Days(Holidays));
        var thursday = D(2026, 12, 24);
        Check(new MarketTenor("SPOT").SpotDate(thursday, closed, 2) == D(2026, 12, 30), "spot over the holidays");
        Check(new MarketTenor("SN").SettlementStart(thursday, closed, 2) == D(2026, 12, 30), "SN start over the holidays");
        Check(new MarketTenor("SN").SettlementEnd(thursday, closed, 2) == D(2026, 12, 31), "SN end over the holidays");
        Check(new MarketTenor("TN").SettlementStart(thursday, closed, 2) == D(2026, 12, 29), "TN start over the holidays");
        Check(new MarketTenor("TN").SettlementEnd(thursday, closed, 2) == D(2026, 12, 30), "TN end over the holidays");

        var friday = D(2027, 1, 8);
        foreach (var text in new[] { "ON", "TN", "SN" })
        {
            var label = new MarketTenor(text);
            Throws<ArgumentException>(() => label.SettlementStart(friday, weekdays, -1), text + " with a negative lag");
            Throws<ArgumentException>(() => label.SettlementEnd(friday, weekdays, -1), text + " end with a negative lag");
            Throws<ArgumentException>(() => label.SettlementStart(null, weekdays, 2), text + " with no date");
            Throws<ArgumentException>(() => label.SpotDate(friday, weekdays, 2), text + " is not spot");
        }
        Throws<ArgumentException>(() => new MarketTenor("SPOT").SettlementStart(friday, weekdays, 2), "SPOT has no interval");
        Throws<ArgumentException>(() => new MarketTenor("SPOT").SpotDate(friday, weekdays, -1), "spot with a negative lag");
        Throws<ArgumentException>(() => new MarketTenor("SPOT").SpotDate(null, weekdays, 2), "spot with no date");

        // each accessor works for its own kind only
        var decisions = new CalendarDates(Days(friday));
        foreach (var text in new[] { "3M", "ON", "SPOT", "0IM", "Z27", "BJAN", "1ECB" })
        {
            var label = new MarketTenor(text);
            if (label.Kind() != MarketTenorKind.Settlement)
            {
                Throws<ArgumentException>(() => label.SettlementStart(friday, weekdays, 2), text + " settlement start");
                Throws<ArgumentException>(() => label.SettlementEnd(friday, weekdays, 2), text + " settlement end");
                Throws<ArgumentException>(() => label.SpotDate(friday, weekdays, 2), text + " spot date");
            }
            if (label.Kind() != MarketTenorKind.Future)
            {
                Throws<ArgumentException>(() => label.Year(), text + " year");
                Throws<ArgumentException>(() => label.Month(), text + " month");
            }
            if (label.Kind() != MarketTenorKind.NamedMonth) Throws<ArgumentException>(() => label.MonthBoundary(2027), text + " month boundary");
            if (label.Kind() != MarketTenorKind.PolicyMeeting) Throws<ArgumentException>(() => label.MeetingDate(friday, 1, decisions), text + " meeting date");
        }
    }

    static void TestNamedMonthsAndMeetings()
    {
        var january = new MarketTenor("BJAN");
        foreach (int year in new[] { 0, -1, 32768 }) Throws<ArgumentException>(() => january.MonthBoundary(year), "year " + year);
        Throws(() => january.MonthBoundary(32767), "a year DateOnly cannot hold");
        Check(new MarketTenor("EFEB").MonthBoundary(2024) == D(2024, 2, 29), "leap February");
        Check(new MarketTenor("EFEB").MonthBoundary(2100) == D(2100, 2, 28), "2100 is not a leap year");
        Check(new MarketTenor("EFEB").MonthBoundary(2000) == D(2000, 2, 29), "2000 is a leap year");
        Check(new MarketTenor("EFEB").MonthBoundary(1900) == D(1900, 2, 28), "1900 is not a leap year");

        string[] banks = { "FOMC", "ECB", "BOE", "BOJ", "SNB", "BOC", "RBA", "RBNZ", "NOB", "RIKS" };
        for (int i = 0; i < banks.Length; i++)
        {
            Check(new MarketTenor("1" + banks[i]).Equals(new MarketTenor($"1CB[{i + 1}]")), banks[i] + " by index");
            Check(new MarketTenor($"1CB[{i + 1}]").ToString() == "1" + banks[i], banks[i] + " prints by name");
            Check(new MarketTenor("2" + banks[i]).Kind() == MarketTenorKind.PolicyMeeting, banks[i] + " is a meeting");
        }
        var meetings = new[] { D(2027, 1, 28), D(2027, 3, 18), D(2027, 4, 29), D(2027, 6, 10), D(2027, 7, 22) };
        var schedule = new CalendarDates(Days(meetings));
        var reference = D(2027, 2, 4);
        Check(new MarketTenor("1ECB").MeetingDate(reference, 2, schedule) == meetings[1], "next meeting");
        Check(new MarketTenor("2ECB").MeetingDate(reference, 2, schedule) == meetings[2], "second meeting");
        Check(new MarketTenor("4ECB").MeetingDate(reference, 2, schedule) == meetings[4], "fourth meeting");
        Check(new MarketTenor("1ECB").MeetingDate(meetings[1], 2, schedule) == meetings[2], "a meeting today counts as past");
        Check(new MarketTenor("-1ECB").MeetingDate(reference, 2, schedule) == meetings[0], "previous meeting");
        Check(new MarketTenor("-1ECB").MeetingDate(meetings[1], 2, schedule) == meetings[0], "previous of a meeting day");
        Throws<ArgumentException>(() => new MarketTenor("1ECB").MeetingDate(reference, 3, schedule), "another bank's schedule");
        Throws<IndexOutOfRangeException>(() => new MarketTenor("1ECB").MeetingDate(reference, 2, new CalendarDates(new List<DateOnly?>())), "an empty schedule");
        Throws<IndexOutOfRangeException>(() => new MarketTenor("5ECB").MeetingDate(reference, 2, schedule), "a fifth meeting after the fourth");
        Throws<IndexOutOfRangeException>(() => new MarketTenor("-5ECB").MeetingDate(reference, 2, schedule), "a fifth meeting before");
    }

    sealed class Weekly : BusinessDayConvention
    {
        public override DateOnly? Adjust(DateOnly? baseDate) => baseDate;
        public override DateOnly? Roll(DateOnly? d, string t) => d!.Value.AddDays(7 * int.Parse(t[..^1]));
    }

    // ---- the only way to add a tenor to a date ----

    static string Describe(MethodInfo m) => m.DeclaringType!.Name + "." + m.Name;

    static void TestRollIsTheOnlyWayToAddATenor()
    {
        var assembly = typeof(MarketTenor).Assembly;
        var takers = new SortedSet<string>();
        foreach (var type in assembly.GetExportedTypes().Where(t => t.Namespace == "Khwarizmi.Datetime"))
            foreach (var method in type.GetMethods(BindingFlags.Public | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly))
            {
                var parameters = method.GetParameters().Select(p => p.ParameterType).ToList();
                bool date = parameters.Contains(typeof(DateOnly?));
                bool tenor = parameters.Contains(typeof(MarketTenor)) || (type == typeof(MarketTenor) && !method.IsStatic) || parameters.Contains(typeof(string));
                if (date && tenor && method.ReturnType == typeof(DateOnly?)) takers.Add(Describe(method));
            }
        // Roll adds a tenor, and so do Next, Previous and Advance of a convention made from an enum
        // (the roll sequence of ISDA 4.11). The four methods of a market tenor find the date a label
        // names (spot, a settlement interval, a meeting) from inputs a label cannot hold; they do not add it.
        var expected = new[]
        {
            "BusinessDayConvention.Roll", "BusinessDayConventionFromConvention.Advance",
            "BusinessDayConventionFromConvention.Next", "BusinessDayConventionFromConvention.Previous",
            "BusinessDayConventionFromConvention.Roll", "MarketTenor.MeetingDate", "MarketTenor.SettlementEnd",
            "MarketTenor.SettlementStart", "MarketTenor.SpotDate",
        };
        Check(takers.SetEquals(expected), "methods taking a date and a tenor: " + string.Join(", ", takers));
        var rolls = typeof(BusinessDayConvention).GetMethods().Where(m => m.Name == "Roll").Select(m => m.GetParameters()[1].ParameterType).ToList();
        Check(rolls.Count == 2 && rolls.Contains(typeof(string)) && rolls.Contains(typeof(MarketTenor)), "Roll has the two overloads");

        var names = typeof(MarketTenor).GetMethods(BindingFlags.Public | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly)
            .Select(m => m.Name).ToHashSet();
        Check(!names.Any(n => n.StartsWith("op_") || n is "Add" or "Plus" or "Advance" or "Next"), "a market tenor has no arithmetic: " + string.Join(", ", names));
        Check(typeof(MarketTenor).GetMethods().All(m => !m.Name.StartsWith("op_")), "no operators");
        Check(Enum.GetNames<MarketTenorKind>().SequenceEqual(new[] { "Duration", "Settlement", "Imm", "Future", "NamedMonth", "PolicyMeeting" }), "the kinds");
        Check(Enum.GetValues<TenorUnit>().ToDictionary(u => u.ToString(), u => (int)u)
            .OrderBy(p => p.Value).Select(p => p.Key + "=" + p.Value)
            .SequenceEqual(new[] { "Invalid=-1", "Day=0", "BusinessDay=1", "Week=2", "Month=3", "Year=4" }), "the units");

        var weekly = new Weekly();
        Check(weekly.Roll(D(2026, 1, 1), "2W") == D(2026, 1, 15), "a C# convention takes over Roll");
    }

    public static int Main()
    {
        CalendarRegistry.RegisterCalendar(Cal, new CalendarSingle(Weekend.SaturdaySunday, Days(Holidays)));
        try
        {
            TestLabels();
            TestEqualityAndHash();
            TestRollMatchesDateArithmetic();
            TestRollErrors();
            TestImm();
            TestSettlement();
            TestNamedMonthsAndMeetings();
            TestRollIsTheOnlyWayToAddATenor();
        }
        finally { CalendarRegistry.UnregisterCalendar(Cal); }
        Console.WriteLine("ALL " + checks + " TENOR CHECKS PASSED");
        return 0;
    }
}
