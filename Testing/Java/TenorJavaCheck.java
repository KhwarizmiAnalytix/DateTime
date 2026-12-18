// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

import java.io.File;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.net.URISyntaxException;
import java.time.DayOfWeek;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;
import java.util.function.UnaryOperator;
import java.util.jar.JarFile;
import khwarizmi.datetime.*;

/**
 * Every use of a tenor through the Java binding: ctest runs it as DateTime.bindings.java.TenorJavaCheck.
 * A tenor is a value here: a String for a duration, a MarketTenor for every kind of label. The only
 * method that adds one to a date is BusinessDayConvention.roll. The expected dates come from
 * java.time and plain arithmetic, never from the library.
 */
public class TenorJavaCheck {
    static int checks = 0;

    static void check(boolean ok, String what) {
        checks++;
        if (!ok) throw new AssertionError(what);
    }

    static LocalDate d(int y, int m, int day) { return LocalDate.of(y, m, day); }

    static Throwable thrown(Runnable r) {
        try { r.run(); } catch (Throwable t) { return t; }
        return null;
    }

    static void throwsA(Class<? extends Throwable> type, Runnable r, String what) {
        Throwable t = thrown(r);
        check(type.isInstance(t), what + " throws " + type.getSimpleName() + " (got " + t + ")");
    }

    static void throwsAny(Runnable r, String what) { check(thrown(r) != null, what + " throws"); }

    // ---- the expected values: plain date arithmetic ----

    static final List<LocalDate> HOLIDAYS = List.of(d(2026, 12, 25), d(2026, 12, 28), d(2027, 1, 1), d(2027, 3, 26));
    static final String CAL = "TENOR_TEST";

    static boolean isBusinessDay(LocalDate day) {
        return day.getDayOfWeek() != DayOfWeek.SATURDAY && day.getDayOfWeek() != DayOfWeek.SUNDAY
            && !HOLIDAYS.contains(day);
    }

    static LocalDate step(LocalDate day, int direction) {
        day = day.plusDays(direction);
        while (!isBusinessDay(day)) day = day.plusDays(direction);
        return day;
    }

    static LocalDate following(LocalDate day) { return isBusinessDay(day) ? day : step(day, 1); }
    static LocalDate preceding(LocalDate day) { return isBusinessDay(day) ? day : step(day, -1); }

    static LocalDate modFollowing(LocalDate day) {
        var r = following(day);
        return r.getMonth() == day.getMonth() ? r : preceding(day);
    }

    static LocalDate modPreceding(LocalDate day) {
        var r = preceding(day);
        return r.getMonth() == day.getMonth() ? r : following(day);
    }

    static boolean isLastBusinessDay(LocalDate day) {
        return isBusinessDay(day) && step(day, 1).getMonth() != day.getMonth();
    }

    static LocalDate businessDays(LocalDate day, int count) {
        for (int i = 0; i < Math.abs(count); i++) day = step(day, count > 0 ? 1 : -1);
        return day;
    }

    static final Map<String, UnaryOperator<LocalDate>> ADJUST = Map.of(
        "NONE", day -> day,
        "FOLLOWING," + CAL, TenorJavaCheck::following,
        "PRECEDING," + CAL, TenorJavaCheck::preceding,
        "MODFOLLOWING," + CAL, TenorJavaCheck::modFollowing,
        "MODPRECEDING," + CAL, TenorJavaCheck::modPreceding,
        "FRN," + CAL, TenorJavaCheck::modFollowing);

    static LocalDate expectedRoll(String convention, LocalDate day, String label) {
        int count = Integer.parseInt(label.substring(0, label.length() - 1));
        char unit = Character.toUpperCase(label.charAt(label.length() - 1));
        var adjust = ADJUST.get(convention);
        if (count == 0) return adjust.apply(day);
        if (unit == 'D') return day.plusDays(count);
        if (unit == 'B') return businessDays(day, count);
        if (unit == 'W') return adjust.apply(day.plusDays(7L * count));
        int months = count * (unit == 'Y' ? 12 : 1);
        if (convention.startsWith("FRN") && months > 0 && isLastBusinessDay(day)) {
            var target = day.plusMonths(months);
            return preceding(target.withDayOfMonth(target.lengthOfMonth()));
        }
        return adjust.apply(day.plusMonths(months));
    }

    static LocalDate thirdWednesday(int year, int month) {
        var first = d(year, month, 1);
        return first.plusDays(((DayOfWeek.WEDNESDAY.getValue() - first.getDayOfWeek().getValue()) + 7) % 7 + 14);
    }

    static BusinessDayConvention convention(String text) { return BusinessDayConvention.fromString(text); }

    static MarketTenor label(String text) { return new MarketTenor(text); }

    // ---- labels ----

    record Label(String text, MarketTenorKind kind, String canonical) {}

    static final List<Label> LABELS = List.of(
        new Label("3M", MarketTenorKind.DURATION, "3m"), new Label("3m", MarketTenorKind.DURATION, "3m"),
        new Label("+3M", MarketTenorKind.DURATION, "3m"), new Label("-3M", MarketTenorKind.DURATION, "-3m"),
        new Label("0D", MarketTenorKind.DURATION, "0d"), new Label("30d", MarketTenorKind.DURATION, "30d"),
        new Label("5B", MarketTenorKind.DURATION, "5b"), new Label("-2b", MarketTenorKind.DURATION, "-2b"),
        new Label("2W", MarketTenorKind.DURATION, "2w"), new Label("1Y", MarketTenorKind.DURATION, "1y"),
        new Label("12M", MarketTenorKind.DURATION, "12m"), new Label("007D", MarketTenorKind.DURATION, "7d"),
        new Label("ON", MarketTenorKind.SETTLEMENT, "ON"), new Label("on", MarketTenorKind.SETTLEMENT, "ON"),
        new Label("O/N", MarketTenorKind.SETTLEMENT, "ON"), new Label("TN", MarketTenorKind.SETTLEMENT, "TN"),
        new Label("T/N", MarketTenorKind.SETTLEMENT, "TN"), new Label("SN", MarketTenorKind.SETTLEMENT, "SN"),
        new Label("s/n", MarketTenorKind.SETTLEMENT, "SN"), new Label("SPOT", MarketTenorKind.SETTLEMENT, "SPOT"),
        new Label("Spot", MarketTenorKind.SETTLEMENT, "SPOT"),
        new Label("0IM", MarketTenorKind.IMM, "0IM"), new Label("1IM", MarketTenorKind.IMM, "1IM"),
        new Label("+2im", MarketTenorKind.IMM, "2IM"), new Label("-1IM", MarketTenorKind.IMM, "-1IM"),
        new Label("12IM", MarketTenorKind.IMM, "12IM"),
        new Label("F26", MarketTenorKind.FUTURE, "F26"), new Label("Z27", MarketTenorKind.FUTURE, "Z27"),
        new Label("z27", MarketTenorKind.FUTURE, "Z27"), new Label("DEC27", MarketTenorKind.FUTURE, "Z27"),
        new Label("jan26", MarketTenorKind.FUTURE, "F26"), new Label("H00", MarketTenorKind.FUTURE, "H00"),
        new Label("Z99", MarketTenorKind.FUTURE, "Z99"), new Label("OCT27", MarketTenorKind.FUTURE, "V27"),
        new Label("BJAN", MarketTenorKind.NAMED_MONTH, "BJAN"), new Label("EJAN", MarketTenorKind.NAMED_MONTH, "EJAN"),
        new Label("bfeb", MarketTenorKind.NAMED_MONTH, "BFEB"), new Label("EDEC", MarketTenorKind.NAMED_MONTH, "EDEC"),
        new Label("1ECB", MarketTenorKind.POLICY_MEETING, "1ECB"), new Label("3boe", MarketTenorKind.POLICY_MEETING, "3BOE"),
        new Label("-1FOMC", MarketTenorKind.POLICY_MEETING, "-1FOMC"), new Label("2RIKS", MarketTenorKind.POLICY_MEETING, "2RIKS"),
        new Label("1CB[3]", MarketTenorKind.POLICY_MEETING, "1BOE"));

    static final String[] INVALID = {
        "", " ", "INVALID", "M", "D", "3", "3Q", "3 M", " 3M", "3M ", "1.5M", "1,5M", "--3M", "+-3M", "-+3M",
        "3MM", "M3", "x", "QUARTERLY", "ANNUAL", "2147483648D", "99999999999M", "-2147483649D", "2024-01-01",
        "20240101", "OCT", "BOCT27", "EOCT27", "BXXX", "EJANE", "Z7", "Z", "Z2027", "I27", "DEC7", "DEC2027",
        "0ECB", "ECB", "1XYZ", "1CB[]", "1CB[x]", "1CB[0]", "1CB[11]", "1CB[99]", "IM", "1.5IM", "-", "+",
        "ON1", "SPOTT", "S/T", "SS/N"};

    static void testLabels() {
        for (var l : LABELS) {
            var tenor = label(l.text());
            check(tenor.kind() == l.kind(), l.text() + " is " + l.kind());
            check(tenor.toString().equals(l.canonical()), l.text() + " prints as " + l.canonical() + " (got " + tenor + ")");
            check(label(l.canonical()).equals(tenor), l.canonical() + " means the same as " + l.text());
            check(MarketTenor.fromString(l.text()).equals(tenor), "fromString " + l.text());
        }
        for (var text : INVALID) throwsA(IllegalArgumentException.class, () -> label(text), "label '" + text + "'");
        check(thrown(() -> MarketTenor.fromString("3Q")).getMessage().contains("'Q'"), "the error names the unit");

        String codes = "FGHJKMNQUVXZ";
        String[] names = "JAN FEB MAR APR MAY JUN JUL AUG SEP OCT NOV DEC".split(" ");
        for (int m = 1; m <= 12; m++) {
            for (int year : new int[] {2000, 2026, 2099}) {
                var l = label(String.format("%c%02d", codes.charAt(m - 1), year % 100));
                check(l.kind() == MarketTenorKind.FUTURE && l.year() == year && l.month() == m, "futures " + l);
                check(l.equals(label(String.format("%s%02d", names[m - 1], year % 100))), "long form of " + l);
            }
            for (int year : new int[] {1, 1900, 2000, 2024, 2025, 2100, 9999}) {
                int days = d(year, m, 1).lengthOfMonth();
                check(label("B" + names[m - 1]).monthBoundary(year).equals(d(year, m, 1)), "B" + names[m - 1] + " " + year);
                check(label("E" + names[m - 1]).monthBoundary(year).equals(d(year, m, days)), "E" + names[m - 1] + " " + year);
            }
        }
        throwsAny(() -> label("Z100"), "year 2100 contract");
        check(label("Z00").year() == 2000 && label("Z99").year() == 2099, "contract years 2000..2099");
    }

    static void testEqualityAndHash() {
        String[][] same = {{"DEC27", "Z27"}, {"3M", "+3m"}, {"S/N", "SN"}, {"2IM", "+2im"}};
        for (var pair : same) {
            check(label(pair[0]).equals(label(pair[1])), pair[0] + " equals " + pair[1]);
            check(label(pair[0]).hashCode() == label(pair[1]).hashCode(), pair[0] + " hashes as " + pair[1]);
        }
        String[] texts = {"3M", "6M", "3Y", "3B", "3D", "3W", "ON", "TN", "SN", "SPOT", "3IM", "Z27", "Z28", "H27",
            "BJAN", "EJAN", "BFEB", "1ECB", "2ECB", "1BOE", "-3M", "-3IM", "-1ECB"};
        List<MarketTenor> labels = new ArrayList<>();
        for (var text : texts) labels.add(label(text));
        for (int i = 0; i < labels.size(); i++)
            for (int j = 0; j < labels.size(); j++)
                check(labels.get(i).equals(labels.get(j)) == (i == j), texts[i] + " against " + texts[j]);
        Set<Integer> hashes = new HashSet<>();
        for (var l : labels) hashes.add(l.hashCode());
        check(hashes.size() == labels.size(), "all hashes differ");
        check(new HashSet<>(labels).size() == labels.size(), "usable as set members");
        check(!label("3M").equals("3M"), "a label is not its text");
        check(!label("12M").equals(label("1Y")), "12M is not 1Y");
        check(!label("7D").equals(label("1W")), "7D is not 1W");
    }

    // ---- roll ----

    static final String[] DURATIONS = {
        "0D", "1D", "2D", "3D", "10D", "-1D", "-3D", "-10D", "0W", "1W", "2W", "-1W", "-2W",
        "0M", "1M", "2M", "3M", "6M", "11M", "12M", "13M", "-1M", "-3M", "-12M",
        "0Y", "1Y", "2Y", "10Y", "-1Y", "-2Y", "1B", "2B", "3B", "5B", "-1B", "-2B", "-5B"};

    static List<LocalDate> startDates() {
        List<LocalDate> days = new ArrayList<>();
        for (int i = 0; i < 80; i++) days.add(d(2026, 11, 20).plusDays(i));
        days.addAll(List.of(d(2024, 2, 28), d(2024, 2, 29), d(2024, 3, 31), d(2023, 12, 31), d(2026, 1, 31),
            d(2026, 5, 31), d(2026, 8, 31), d(2026, 11, 30)));
        return days;
    }

    static void testRollMatchesDateArithmetic() {
        for (var text : ADJUST.keySet()) {
            var rule = convention(text);
            for (var start : startDates())
                for (var duration : DURATIONS) {
                    if (duration.endsWith("B") && text.equals("NONE")) continue;
                    // FRN walks backwards through previous(): checked on its own below
                    if (text.startsWith("FRN") && duration.startsWith("-")
                        && (duration.endsWith("M") || duration.endsWith("Y")) && isLastBusinessDay(start)) continue;
                    var expected = expectedRoll(text, start, duration);
                    check(rule.roll(start, duration).equals(expected), text + " " + start + " + " + duration);
                    check(rule.roll(start, label(duration)).equals(expected), text + " " + start + " + market tenor " + duration);
                }
        }

        var following = convention("FOLLOWING," + CAL);
        check(following.roll(d(2026, 11, 13), "1m").equals(following.roll(d(2026, 11, 13), "+1M"))
            && following.roll(d(2026, 11, 13), "01M").equals(following.roll(d(2026, 11, 13), "1M")), "case and sign do not matter");
        check(following.roll(d(2026, 12, 24), "1D").equals(d(2026, 12, 25)), "days are not adjusted");
        check(following.roll(d(2026, 12, 24), "1B").equals(d(2026, 12, 29)), "business days skip holidays");
        check(following.roll(d(2026, 12, 25), "0D").equals(d(2026, 12, 29)), "a zero tenor adjusts");
        check(following.roll(null, "1M") == null && following.roll(null, label("1B")) == null, "an invalid date stays invalid");

        var none = convention("NONE");
        Object[][] cases = {
            {d(2026, 1, 31), "1M", d(2026, 2, 28)}, {d(2024, 1, 31), "1M", d(2024, 2, 29)},
            {d(2026, 3, 31), "-1M", d(2026, 2, 28)}, {d(2024, 2, 29), "1Y", d(2025, 2, 28)},
            {d(2024, 2, 29), "4Y", d(2028, 2, 29)}, {d(2024, 2, 29), "-1Y", d(2023, 2, 28)},
            {d(2026, 8, 31), "6M", d(2027, 2, 28)}, {d(2026, 12, 31), "1D", d(2027, 1, 1)},
            {d(2026, 1, 1), "-1D", d(2025, 12, 31)}, {d(2000, 6, 15), "99Y", d(2099, 6, 15)}};
        for (var c : cases) check(none.roll((LocalDate) c[0], (String) c[1]).equals(c[2]), c[0] + " + " + c[1]);

        var frn = convention("FRN," + CAL);
        check(frn.roll(d(2026, 11, 30), "1M").equals(d(2026, 12, 31)), "FRN keeps the last business day");
        check(frn.roll(d(2026, 12, 31), "1M").equals(d(2027, 1, 29)), "FRN: 31 Jan is a Sunday");
        check(frn.roll(d(2026, 12, 31), "2M").equals(d(2027, 2, 26)), "FRN: 28 Feb is a Sunday");
        for (var start : startDates())
            for (var duration : new String[] {"-1M", "-3M", "-1Y"})
                check(isBusinessDay(frn.roll(start, duration)), "FRN backwards " + start + " " + duration);

        check(convention("EOM").roll(d(2026, 1, 15), "1M").equals(d(2026, 2, 28)), "EOM after a month");
        check(convention("EOM").roll(d(2026, 1, 15), "2W").equals(d(2026, 1, 31)), "EOM after weeks");
        check(convention("EOM").roll(d(2026, 1, 15), "1D").equals(d(2026, 1, 16)), "EOM leaves days alone");
    }

    static void testRollErrors() {
        var none = convention("NONE");
        for (var text : new String[] {"3Q", "M", "1.5M", "1M ", "x", "+-3M", "2147483648D"}) {
            var t = thrown(() -> none.roll(d(2026, 1, 1), text));
            check(t instanceof IllegalArgumentException && t.getMessage().toLowerCase().contains("tenor"), "roll by '" + text + "'");
        }
        for (var text : new String[] {"", "INVALID"}) {
            var t = thrown(() -> none.roll(d(2026, 1, 1), text));
            check(t instanceof IllegalArgumentException && t.getMessage().contains("invalid tenor"), "roll by empty '" + text + "'");
        }
        for (var text : new String[] {"ON", "TN", "SN", "SPOT", "Z27", "BJAN", "1ECB", "0IM"})
            throwsA(IllegalArgumentException.class, () -> none.roll(d(2026, 1, 1), text), "roll by the label text " + text);
        for (var duration : new String[] {"1B", "-1B", "5B"}) {
            var t = thrown(() -> none.roll(d(2026, 1, 5), duration));
            check(t instanceof IllegalArgumentException && t.getMessage().contains("alendar"), "no calendar for " + duration);
            var u = thrown(() -> none.roll(d(2026, 1, 5), label(duration)));
            check(u instanceof IllegalArgumentException && u.getMessage().contains("alendar"), "no calendar for market " + duration);
        }
        none.roll(d(2026, 1, 5), "5D");
        for (var duration : new String[] {"99999Y", "-99999Y", "1200000M"}) {
            var t = thrown(() -> none.roll(d(2026, 1, 1), duration));
            check(t instanceof IllegalArgumentException && t.getMessage().contains("year range"), "out of range " + duration);
        }
        check(none.roll(d(9998, 12, 31), "1Y").equals(d(9999, 12, 31)), "the last year of a Python date");

        for (var text : new String[] {"ON", "TN", "SN", "SPOT", "Z27", "BJAN", "EDEC", "1ECB", "-2BOE"})
            for (var rule : new String[] {"NONE", "FOLLOWING," + CAL, "IMM"}) {
                var t = thrown(() -> convention(rule).roll(d(2026, 1, 5), label(text)));
                check(t instanceof IllegalArgumentException && t.getMessage().contains("only durations and IMM"), rule + " rejects " + text);
            }
    }

    static void testImm() {
        for (var text : new String[] {"NONE", "FOLLOWING," + CAL, "MODFOLLOWING," + CAL, "PRECEDING," + CAL}) {
            var rule = convention(text);
            var starts = startDates().subList(0, 40);
            for (var start : starts)
                for (int n : new int[] {-14, -5, -1, 0, 1, 2, 5, 14}) {
                    var target = start.plusMonths(n);
                    var expected = ADJUST.get(text).apply(thirdWednesday(target.getYear(), target.getMonthValue()));
                    check(rule.roll(start, label(n + "IM")).equals(expected), text + " " + start + " " + n + "IM");
                }
        }
        for (var name : new String[] {"IMM", "IMMAUD", "IMMCAD", "IMMNZD", "IMM_CDS"}) {
            var rule = convention(name);
            for (var start : new LocalDate[] {d(2026, 1, 1), d(2026, 1, 31), d(2026, 12, 20), d(2024, 2, 29)})
                for (int n : new int[] {-13, -3, -1, 0, 1, 2, 12, 25})
                    check(rule.roll(start, label(n + "IM")).equals(rule.roll(start, n + "M")), name + " " + start + " " + n + "IM is " + n + "M");
        }
        var wednesday = thirdWednesday(2027, 3);
        CalendarRegistry.registerCalendar("TENOR_IMM", new CalendarSingle(Weekend.SATURDAY_SUNDAY, List.of(wednesday)));
        try {
            check(convention("FOLLOWING,TENOR_IMM").roll(d(2027, 2, 1), label("1IM")).equals(wednesday.plusDays(1)), "a closed third Wednesday: following");
            check(convention("PRECEDING,TENOR_IMM").roll(d(2027, 2, 1), label("1IM")).equals(wednesday.minusDays(1)), "a closed third Wednesday: preceding");
        } finally {
            CalendarRegistry.unregisterCalendar("TENOR_IMM");
        }
        check(convention("NONE").roll(d(2027, 1, 31), label("0IM")).equals(d(2027, 1, 20)), "0IM is this month's third Wednesday");
        throwsA(IllegalArgumentException.class, () -> convention("NONE").roll(null, label("1IM")), "an IMM offset from no date");
    }

    // ---- settlement, named months, meetings ----

    static LocalDate weekdayStep(LocalDate day) {
        day = day.plusDays(1);
        while (day.getDayOfWeek() == DayOfWeek.SATURDAY || day.getDayOfWeek() == DayOfWeek.SUNDAY) day = day.plusDays(1);
        return day;
    }

    static LocalDate weekdayAdvance(LocalDate day, int count) {
        for (int i = 0; i < count; i++) day = weekdayStep(day);
        return day;
    }

    static void testSettlement() {
        var weekdays = new CalendarSingle(Weekend.SATURDAY_SUNDAY);
        for (int lag : new int[] {0, 1, 2, 3, 5})
            for (int i = 0; i < 14; i++) {
                var trade = d(2027, 1, 4).plusDays(i);
                if (trade.getDayOfWeek() == DayOfWeek.SATURDAY || trade.getDayOfWeek() == DayOfWeek.SUNDAY) continue;
                final int days = lag;
                var on = label("ON");
                check(on.settlementStart(trade, weekdays, days).equals(trade) && on.settlementEnd(trade, weekdays, days).equals(weekdayStep(trade)), "ON " + trade);
                var tn = label("TN");
                check(tn.settlementStart(trade, weekdays, days).equals(weekdayStep(trade)) && tn.settlementEnd(trade, weekdays, days).equals(weekdayAdvance(trade, 2)), "TN " + trade);
                var sn = label("SN");
                var spot = weekdayAdvance(trade, lag);
                check(sn.settlementStart(trade, weekdays, days).equals(spot) && sn.settlementEnd(trade, weekdays, days).equals(weekdayStep(spot)), "SN " + trade + " lag " + lag);
                check(label("SPOT").spotDate(trade, weekdays, days).equals(spot), "SPOT " + trade + " lag " + lag);
            }
        var closed = new CalendarSingle(Weekend.SATURDAY_SUNDAY, HOLIDAYS);
        var thursday = d(2026, 12, 24);
        check(label("SPOT").spotDate(thursday, closed, 2).equals(d(2026, 12, 30)), "spot over the holidays");
        check(label("SN").settlementStart(thursday, closed, 2).equals(d(2026, 12, 30)), "SN start over the holidays");
        check(label("SN").settlementEnd(thursday, closed, 2).equals(d(2026, 12, 31)), "SN end over the holidays");
        check(label("TN").settlementStart(thursday, closed, 2).equals(d(2026, 12, 29)), "TN start over the holidays");
        check(label("TN").settlementEnd(thursday, closed, 2).equals(d(2026, 12, 30)), "TN end over the holidays");

        var friday = d(2027, 1, 8);
        for (var text : new String[] {"ON", "TN", "SN"}) {
            var l = label(text);
            throwsA(IllegalArgumentException.class, () -> l.settlementStart(friday, weekdays, -1), text + " with a negative lag");
            throwsA(IllegalArgumentException.class, () -> l.settlementEnd(friday, weekdays, -1), text + " end with a negative lag");
            throwsA(IllegalArgumentException.class, () -> l.settlementStart(null, weekdays, 2), text + " with no date");
            throwsA(IllegalArgumentException.class, () -> l.spotDate(friday, weekdays, 2), text + " is not spot");
        }
        throwsA(IllegalArgumentException.class, () -> label("SPOT").settlementStart(friday, weekdays, 2), "SPOT has no interval");
        throwsA(IllegalArgumentException.class, () -> label("SPOT").spotDate(friday, weekdays, -1), "spot with a negative lag");
        throwsA(IllegalArgumentException.class, () -> label("SPOT").spotDate(null, weekdays, 2), "spot with no date");

        // each accessor works for its own kind only
        var decisions = new CalendarDates(List.of(friday));
        for (var text : new String[] {"3M", "ON", "SPOT", "0IM", "Z27", "BJAN", "1ECB"}) {
            var l = label(text);
            if (l.kind() != MarketTenorKind.SETTLEMENT) {
                throwsA(IllegalArgumentException.class, () -> l.settlementStart(friday, weekdays, 2), text + " settlement start");
                throwsA(IllegalArgumentException.class, () -> l.settlementEnd(friday, weekdays, 2), text + " settlement end");
                throwsA(IllegalArgumentException.class, () -> l.spotDate(friday, weekdays, 2), text + " spot date");
            }
            if (l.kind() != MarketTenorKind.FUTURE) {
                throwsA(IllegalArgumentException.class, l::year, text + " year");
                throwsA(IllegalArgumentException.class, l::month, text + " month");
            }
            if (l.kind() != MarketTenorKind.NAMED_MONTH)
                throwsA(IllegalArgumentException.class, () -> l.monthBoundary(2027), text + " month boundary");
            if (l.kind() != MarketTenorKind.POLICY_MEETING)
                throwsA(IllegalArgumentException.class, () -> l.meetingDate(friday, 1, decisions), text + " meeting date");
        }
    }

    static void testNamedMonthsAndMeetings() {
        var january = label("BJAN");
        for (int year : new int[] {0, -1, 32768}) throwsA(IllegalArgumentException.class, () -> january.monthBoundary(year), "year " + year);
        check(label("EFEB").monthBoundary(2024).equals(d(2024, 2, 29)), "leap February");
        check(label("EFEB").monthBoundary(2100).equals(d(2100, 2, 28)), "2100 is not a leap year");
        check(label("EFEB").monthBoundary(2000).equals(d(2000, 2, 29)), "2000 is a leap year");
        check(label("EFEB").monthBoundary(1900).equals(d(1900, 2, 28)), "1900 is not a leap year");

        String[] banks = {"FOMC", "ECB", "BOE", "BOJ", "SNB", "BOC", "RBA", "RBNZ", "NOB", "RIKS"};
        for (int i = 0; i < banks.length; i++) {
            check(label("1" + banks[i]).equals(label("1CB[" + (i + 1) + "]")), banks[i] + " by index");
            check(label("1CB[" + (i + 1) + "]").toString().equals("1" + banks[i]), banks[i] + " prints by name");
            check(label("2" + banks[i]).kind() == MarketTenorKind.POLICY_MEETING, banks[i] + " is a meeting");
        }
        var meetings = List.of(d(2027, 1, 28), d(2027, 3, 18), d(2027, 4, 29), d(2027, 6, 10), d(2027, 7, 22));
        var schedule = new CalendarDates(meetings);
        var reference = d(2027, 2, 4);
        check(label("1ECB").meetingDate(reference, 2, schedule).equals(meetings.get(1)), "next meeting");
        check(label("2ECB").meetingDate(reference, 2, schedule).equals(meetings.get(2)), "second meeting");
        check(label("4ECB").meetingDate(reference, 2, schedule).equals(meetings.get(4)), "fourth meeting");
        check(label("1ECB").meetingDate(meetings.get(1), 2, schedule).equals(meetings.get(2)), "a meeting today counts as past");
        check(label("-1ECB").meetingDate(reference, 2, schedule).equals(meetings.get(0)), "previous meeting");
        check(label("-1ECB").meetingDate(meetings.get(1), 2, schedule).equals(meetings.get(0)), "previous of a meeting day");
        throwsA(IllegalArgumentException.class, () -> label("1ECB").meetingDate(reference, 3, schedule), "another bank's schedule");
        throwsA(IndexOutOfBoundsException.class, () -> label("1ECB").meetingDate(reference, 2, new CalendarDates(List.of())), "an empty schedule");
        throwsA(IndexOutOfBoundsException.class, () -> label("5ECB").meetingDate(reference, 2, schedule), "a fifth meeting after the fourth");
        throwsA(IndexOutOfBoundsException.class, () -> label("-5ECB").meetingDate(reference, 2, schedule), "a fifth meeting before");
    }

    /** A convention written in Java: the C++ side calls back into it. */
    static class Weekly extends BusinessDayConvention {
        @Override public LocalDate adjust(LocalDate base) { return base; }
        @Override public LocalDate roll(LocalDate day, String tenor) {
            return day.plusDays(7L * Integer.parseInt(tenor.substring(0, tenor.length() - 1)));
        }
    }

    // ---- the only way to add a tenor to a date ----

    static List<Class<?>> classesOfThePackage() throws Exception {
        var location = MarketTenor.class.getProtectionDomain().getCodeSource().getLocation();
        File source;
        try { source = new File(location.toURI()); } catch (URISyntaxException e) { throw new IllegalStateException(e); }
        List<String> names = new ArrayList<>();
        if (source.isFile()) {
            try (var jar = new JarFile(source)) {
                jar.stream().map(e -> e.getName()).filter(n -> n.startsWith("khwarizmi/datetime/") && n.endsWith(".class"))
                    .filter(n -> n.indexOf('/', "khwarizmi/datetime/".length()) < 0)
                    .forEach(n -> names.add(n.substring(0, n.length() - 6).replace('/', '.')));
            }
        } else {
            var folder = new File(source, "khwarizmi/datetime");
            for (var file : folder.list((dir, n) -> n.endsWith(".class"))) names.add("khwarizmi.datetime." + file.substring(0, file.length() - 6));
        }
        List<Class<?>> classes = new ArrayList<>();
        for (var name : names) if (!name.contains("$")) classes.add(Class.forName(name));
        return classes;
    }

    static void testRollIsTheOnlyWayToAddATenor() throws Exception {
        Set<String> takers = new TreeSet<>();
        for (var type : classesOfThePackage())
            for (Method method : type.getDeclaredMethods()) {
                if (!Modifier.isPublic(method.getModifiers()) || method.isSynthetic()) continue;
                var parameters = Arrays.asList(method.getParameterTypes());
                boolean date = parameters.contains(LocalDate.class);
                boolean tenor = parameters.contains(MarketTenor.class)
                    || (type == MarketTenor.class && !Modifier.isStatic(method.getModifiers()))
                    || parameters.contains(String.class);
                if (date && tenor && method.getReturnType() == LocalDate.class) takers.add(type.getSimpleName() + "." + method.getName());
            }
        // roll adds a tenor, and so do next, previous and advance of a convention made from an enum
        // (the roll sequence of ISDA 4.11). The four methods of a market tenor find the date a label
        // names (spot, a settlement interval, a meeting) from inputs a label cannot hold; they do not add it.
        var expected = new TreeSet<>(List.of("BusinessDayConvention.roll", "BusinessDayConventionFromConvention.advance",
            "BusinessDayConventionFromConvention.next", "BusinessDayConventionFromConvention.previous",
            "BusinessDayConventionFromConvention.roll", "MarketTenor.meetingDate",
            "MarketTenor.settlementEnd", "MarketTenor.settlementStart", "MarketTenor.spotDate"));
        check(takers.equals(expected), "methods taking a date and a tenor: " + takers);
        int rolls = 0;
        for (Method method : BusinessDayConvention.class.getMethods())
            if (method.getName().equals("roll") && method.getParameterCount() == 2
                && (method.getParameterTypes()[1] == String.class || method.getParameterTypes()[1] == MarketTenor.class)) rolls++;
        check(rolls == 2, "roll has the two overloads");

        Set<String> names = new HashSet<>();
        for (Method method : MarketTenor.class.getDeclaredMethods()) if (Modifier.isPublic(method.getModifiers())) names.add(method.getName());
        for (var name : List.of("add", "plus", "minus", "advance", "next", "roll"))
            check(!names.contains(name), "a market tenor has no " + name + ": " + names);
        check(Arrays.stream(MarketTenorKind.values()).map(Enum::name).toList()
            .equals(List.of("DURATION", "SETTLEMENT", "IMM", "FUTURE", "NAMED_MONTH", "POLICY_MEETING")), "the kinds");
        check(Arrays.stream(TenorUnit.values()).map(Enum::name).sorted().toList()
            .equals(List.of("BUSINESS_DAY", "DAY", "INVALID", "MONTH", "WEEK", "YEAR")), "the units");

        check(new Weekly().roll(d(2026, 1, 1), "2W").equals(d(2026, 1, 15)), "a Java convention takes over roll");
    }

    public static void main(String[] args) throws Exception {
        CalendarRegistry.registerCalendar(CAL, new CalendarSingle(Weekend.SATURDAY_SUNDAY, HOLIDAYS));
        try {
            testLabels();
            testEqualityAndHash();
            testRollMatchesDateArithmetic();
            testRollErrors();
            testImm();
            testSettlement();
            testNamedMonthsAndMeetings();
            testRollIsTheOnlyWayToAddATenor();
        } finally {
            CalendarRegistry.unregisterCalendar(CAL);
        }
        System.out.println("ALL " + checks + " TENOR CHECKS PASSED");
    }
}
