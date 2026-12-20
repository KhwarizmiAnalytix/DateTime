// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

import java.time.DayOfWeek;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.function.UnaryOperator;
import khwarizmi.datetime.*;

/**
 * Every business day convention, through the Java binding: ctest runs it as
 * DateTime.bindings.java.BusinessDayConventionJavaCheck. Java sees one convention class: its
 * constructor reads the text of from_string ("FOLLOWING,GBLO"), with the calendar registered under
 * a name, and it offers adjust and roll. Every expected date comes from java.time, never from the
 * library, and every day of two years is adjusted by every convention.
 */
public class BusinessDayConventionJavaCheck {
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

    // ---- the expected values: plain date arithmetic ----

    static final List<LocalDate> HOLIDAYS = List.of(
        d(2026, 2, 13), d(2026, 5, 15), d(2026, 5, 25), d(2026, 8, 31), d(2026, 12, 25), d(2026, 12, 28),
        d(2027, 1, 1), d(2027, 3, 26), d(2027, 6, 30));
    static final String CAL = "BDC_TEST";
    static final List<LocalDate> DAYS = new ArrayList<>();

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

    static LocalDate biMonthly(LocalDate day) {
        var r = following(day);
        if (r.getMonth() != day.getMonth() || (day.getDayOfMonth() <= 15 && r.getDayOfMonth() > 15))
            return preceding(day);
        return r;
    }

    /** Strata NEAREST: Sunday and Monday move forward, every other weekday backward. */
    static LocalDate nearestFollowing(LocalDate day) {
        if (isBusinessDay(day)) return day;
        var w = day.getDayOfWeek();
        return (w == DayOfWeek.MONDAY || w == DayOfWeek.SUNDAY) ? following(day) : preceding(day);
    }

    /** The closest business day; the earlier one when two are equally close. */
    static LocalDate nearestPreceding(LocalDate day) {
        if (isBusinessDay(day)) return day;
        for (int k = 1; ; k++) {
            if (isBusinessDay(day.minusDays(k))) return day.minusDays(k);
            if (isBusinessDay(day.plusDays(k))) return day.plusDays(k);
        }
    }

    static LocalDate monthEnd(LocalDate day) { return day.withDayOfMonth(day.lengthOfMonth()); }
    static LocalDate monthStart(LocalDate day) { return day.withDayOfMonth(1); }
    static LocalDate lastBusinessDay(LocalDate day) { return preceding(monthEnd(day)); }
    static LocalDate firstBusinessDay(LocalDate day) { return following(monthStart(day)); }

    /** The n-th (0-based) given weekday of the month of the day. */
    static LocalDate weekdayOf(LocalDate day, DayOfWeek weekday, int n) {
        var first = monthStart(day);
        return first.plusDays(((weekday.getValue() - first.getDayOfWeek().getValue()) + 7) % 7 + 7L * n);
    }

    static LocalDate imm(LocalDate day) { return weekdayOf(day, DayOfWeek.WEDNESDAY, 2); }
    static LocalDate sfe(LocalDate day) { return weekdayOf(day, DayOfWeek.FRIDAY, 1); }
    static LocalDate immAud(LocalDate day) { return step(sfe(day), -1); }

    /** The first Wednesday strictly after the 9th. */
    static LocalDate immNzd(LocalDate day) {
        for (int n = 0; ; n++) {
            var w = weekdayOf(day, DayOfWeek.WEDNESDAY, n);
            if (w.getDayOfMonth() > 9) return w;
        }
    }

    /** The first 20 March, June, September or December on or after the day. */
    static LocalDate immCds(LocalDate day) {
        for (int year = day.getYear(); ; year++)
            for (int month : new int[] {3, 6, 9, 12})
                if (!d(year, month, 20).isBefore(day)) return d(year, month, 20);
    }

    /** The Monday of the ISO week, or the Tuesday when that Monday is a holiday. */
    static LocalDate tbill(LocalDate day) {
        var monday = day.minusDays(day.getDayOfWeek().getValue() - 1);
        return isBusinessDay(monday) ? monday : monday.plusDays(1);
    }

    /** Two London business days back; London is a plain weekend when it is not registered. */
    static LocalDate twoWeekdaysBefore(LocalDate day) {
        for (int i = 0; i < 2; i++) {
            day = day.minusDays(1);
            while (day.getDayOfWeek() == DayOfWeek.SATURDAY || day.getDayOfWeek() == DayOfWeek.SUNDAY)
                day = day.minusDays(1);
        }
        return day;
    }

    static final Map<String, UnaryOperator<LocalDate>> REFERENCE = new LinkedHashMap<>();
    static {
        REFERENCE.put("UNADJUSTED", day -> day);
        REFERENCE.put("FOLLOWING", BusinessDayConventionJavaCheck::following);
        REFERENCE.put("PRECEDING", BusinessDayConventionJavaCheck::preceding);
        REFERENCE.put("MODIFIED_FOLLOWING", BusinessDayConventionJavaCheck::modFollowing);
        REFERENCE.put("MODIFIED_PRECEDING", BusinessDayConventionJavaCheck::modPreceding);
        REFERENCE.put("NEAREST_FOLLOWING", BusinessDayConventionJavaCheck::nearestFollowing);
        REFERENCE.put("NEAREST_PRECEDING", BusinessDayConventionJavaCheck::nearestPreceding);
        REFERENCE.put("LAST_DAY", BusinessDayConventionJavaCheck::monthEnd);
        REFERENCE.put("FIRST_DAY", BusinessDayConventionJavaCheck::monthStart);
        REFERENCE.put("LAST_BUSINESS_DAY", BusinessDayConventionJavaCheck::lastBusinessDay);
        REFERENCE.put("FIRST_BUSINESS_DAY", BusinessDayConventionJavaCheck::firstBusinessDay);
        REFERENCE.put("IMM", BusinessDayConventionJavaCheck::imm);
        REFERENCE.put("IMM_CDS", BusinessDayConventionJavaCheck::immCds);
        REFERENCE.put("IMMAUD", BusinessDayConventionJavaCheck::immAud);
        REFERENCE.put("IMMNZD", BusinessDayConventionJavaCheck::immNzd);
        REFERENCE.put("FRN", BusinessDayConventionJavaCheck::modFollowing);
        REFERENCE.put("SFE", BusinessDayConventionJavaCheck::sfe);
        REFERENCE.put("TBILL", BusinessDayConventionJavaCheck::tbill);
        REFERENCE.put("MODIFIED_FOLLOWING_BI_MONTHLY", BusinessDayConventionJavaCheck::biMonthly);
    }

    static final Set<String> NEEDS_CALENDAR = Set.of(
        "FOLLOWING", "PRECEDING", "MODIFIED_FOLLOWING", "MODIFIED_PRECEDING", "NEAREST_FOLLOWING",
        "NEAREST_PRECEDING", "LAST_BUSINESS_DAY", "FIRST_BUSINESS_DAY", "FRN", "TBILL",
        "MODIFIED_FOLLOWING_BI_MONTHLY");

    /**
     * The conventions that text names, with the text. IMMCAD and IMMAUD are left out: text takes
     * their calendars from the registry, under the names GBLO, CATO, CAMO and AUSY.
     */
    static final Map<String, String> TEXT = new LinkedHashMap<>();
    static {
        TEXT.put("UNADJUSTED", "NONE");
        TEXT.put("FOLLOWING", "FOLLOWING," + CAL);
        TEXT.put("PRECEDING", "PRECEDING," + CAL);
        TEXT.put("MODIFIED_FOLLOWING", "MODFOLLOWING," + CAL);
        TEXT.put("MODIFIED_PRECEDING", "MODPRECEDING," + CAL);
        TEXT.put("NEAREST_FOLLOWING", "NEAREST_FOLLOWING," + CAL);
        TEXT.put("NEAREST_PRECEDING", "NEAREST_PRECEDING," + CAL);
        TEXT.put("LAST_DAY", "EOM");
        TEXT.put("FIRST_DAY", "FIRST_DAY");
        TEXT.put("LAST_BUSINESS_DAY", "LAST_BUSINESS_DAY," + CAL);
        TEXT.put("FIRST_BUSINESS_DAY", "FIRST_BUSINESS_DAY," + CAL);
        TEXT.put("MODIFIED_FOLLOWING_BI_MONTHLY", "MODIFIED_FOLLOWING_BI_MONTHLY," + CAL);
        TEXT.put("SFE", "SFE");
        TEXT.put("TBILL", "TBILL," + CAL);
        TEXT.put("IMM", "IMM");
        TEXT.put("IMM_CDS", "IMM_CDS");
        TEXT.put("IMMNZD", "IMMNZD");
        TEXT.put("FRN", "FRN," + CAL);
        TEXT.put("IMMAUD", "IMMAUD");  // takes no calendar name: reads AUSY from the registry
    }

    static LocalDate addMonths(LocalDate day, int months) { return day.plusMonths(months); }

    static Calendar holidays() { return Calendar.fromHolidays(Weekend.SATURDAY_SUNDAY, HOLIDAYS); }

    static BusinessDayConvention convention(String name) { return new BusinessDayConvention(TEXT.get(name)); }

    // ---- construction: the text of from_string ----

    static void testOnlyTheConventionClassIsBound() {
        for (var hidden : List.of("BusinessDayConventionFromConvention", "BusinessDayConventionType")) {
            boolean found = true;
            try { Class.forName("khwarizmi.datetime." + hidden); } catch (ClassNotFoundException e) { found = false; }
            check(!found, hidden + " is not bound");
        }
        for (var method : BusinessDayConvention.class.getDeclaredMethods())
            check(!List.of("next", "previous", "advance", "convention").contains(method.getName()),
                "BusinessDayConvention has no " + method.getName());
        check(TEXT.keySet().equals(REFERENCE.keySet()), "the text names every convention");
    }

    static void testConstruction() {
        var follow = new BusinessDayConvention("FOLLOWING," + CAL);
        check(follow.toString().equals("FOLLOWING," + CAL), "toString gives the text back");
        check(follow.adjust(d(2026, 8, 31)).equals(d(2026, 9, 1)), "the constructor reads the text");
        var same = BusinessDayConvention.fromString("FOLLOWING," + CAL);
        for (var day : DAYS) check(same.adjust(day).equals(follow.adjust(day)), "fromString agrees on " + day);
        check(new BusinessDayConvention("EOM").adjust(d(2026, 2, 3)).equals(d(2026, 2, 28)), "a convention without a calendar");

        for (var name : NEEDS_CALENDAR) {
            var bare = TEXT.get(name).split(",")[0];
            throwsA(IllegalArgumentException.class, () -> new BusinessDayConvention(bare), bare + " without a calendar");
        }
        for (var text : List.of("EOM," + CAL, "IMM," + CAL, "", "NOT_A_CONVENTION," + CAL, "FOLLOWING,NOT_REGISTERED"))
            throwsA(IllegalArgumentException.class, () -> new BusinessDayConvention(text), "'" + text + "'");

        Calendar.registerCalendar("H1", Calendar.fromHolidays(Weekend.SATURDAY_SUNDAY, List.of(d(2026, 8, 31))));
        Calendar.registerCalendar("H2", Calendar.fromHolidays(Weekend.SATURDAY_SUNDAY, List.of(d(2026, 9, 1))));
        try {
            check(new BusinessDayConvention("FOLLOWING,H1+H2").adjust(d(2026, 8, 31)).equals(d(2026, 9, 2)),
                "a business day in both calendars");
            check(new BusinessDayConvention("FOLLOWING,H1~H2").adjust(d(2026, 8, 31)).equals(d(2026, 8, 31)),
                "a business day in either calendar");
        } finally {
            Calendar.unregisterCalendar("H1");
            Calendar.unregisterCalendar("H2");
        }
    }

    // ---- what each convention does, on every day of two years ----

    static void testAdjust() {
        for (var entry : REFERENCE.entrySet()) {
            var type = entry.getKey();
            var c = convention(type);
            for (var day : DAYS) {
                var got = c.adjust(day);
                var want = entry.getValue().apply(day);
                check(got.equals(want), type + " adjusts " + day + " to " + want + " (got " + got + ")");
            }
        }
        var cad = new BusinessDayConvention("IMMCAD");  // GBLO, CATO and CAMO are not registered
        for (var day : DAYS)
            check(cad.adjust(day).equals(twoWeekdaysBefore(imm(day))), "IMMCAD on " + day);
    }

    static void testTheCasesTheRulesExistFor() {
        var holiday = d(2026, 8, 31);
        var saturday = d(2026, 8, 29);
        check(convention("FOLLOWING").adjust(saturday).equals(d(2026, 9, 1)), "following");
        check(convention("MODIFIED_FOLLOWING").adjust(saturday).equals(d(2026, 8, 28)), "modified following");
        check(convention("FRN").adjust(holiday).equals(d(2026, 8, 28)), "FRN");
        check(convention("PRECEDING").adjust(holiday).equals(d(2026, 8, 28)), "preceding");
        check(convention("MODIFIED_PRECEDING").adjust(d(2026, 8, 1)).equals(d(2026, 8, 3)), "modified preceding");
        check(convention("NEAREST_PRECEDING").adjust(holiday).equals(d(2026, 9, 1)), "nearest preceding");
        check(convention("LAST_BUSINESS_DAY").adjust(d(2026, 8, 3)).equals(d(2026, 8, 28)), "last business day");
        check(convention("FIRST_BUSINESS_DAY").adjust(d(2026, 8, 20)).equals(d(2026, 8, 3)), "first business day");
        check(convention("SFE").adjust(d(2026, 8, 3)).equals(d(2026, 8, 14)), "SFE: second Friday");
        // Monday 25 May is a holiday: the bill is on Tuesday
        check(convention("TBILL").adjust(d(2026, 5, 27)).equals(d(2026, 5, 26)), "TBILL after a Monday holiday");
        check(convention("TBILL").adjust(d(2026, 5, 22)).equals(d(2026, 5, 18)), "TBILL on a Monday");
        check(convention("TBILL").adjust(d(2026, 5, 6)).equals(d(2026, 5, 4)), "TBILL");
        // 15 May is a holiday: Monday 18 May would leave the first half of the month
        check(convention("MODIFIED_FOLLOWING_BI_MONTHLY").adjust(d(2026, 5, 15)).equals(d(2026, 5, 14)), "bi-monthly");
        check(convention("IMMNZD").adjust(d(2026, 9, 1)).equals(d(2026, 9, 16)), "IMMNZD: the 9th is a Wednesday");
    }

    // ---- tenors: roll ----

    static void testRoll() {
        var kinds = Map.of(
            "FOLLOWING", (UnaryOperator<LocalDate>) BusinessDayConventionJavaCheck::following,
            "PRECEDING", (UnaryOperator<LocalDate>) BusinessDayConventionJavaCheck::preceding,
            "MODIFIED_FOLLOWING", (UnaryOperator<LocalDate>) BusinessDayConventionJavaCheck::modFollowing,
            "NEAREST_FOLLOWING", (UnaryOperator<LocalDate>) BusinessDayConventionJavaCheck::nearestFollowing);
        var months = Map.of("1M", 1, "3M", 3, "-2M", -2, "1Y", 12, "-1Y", -12);
        for (var kind : kinds.entrySet()) {
            var c = convention(kind.getKey());
            for (int i = 0; i < DAYS.size(); i += 7)
                for (var m : months.entrySet())
                    check(c.roll(DAYS.get(i), m.getKey()).equals(kind.getValue().apply(addMonths(DAYS.get(i), m.getValue()))),
                        kind.getKey() + " rolls " + DAYS.get(i) + " by " + m.getKey());
        }
        var following = convention("FOLLOWING");
        for (int i = 0; i < DAYS.size(); i += 5) {
            var day = DAYS.get(i);
            check(following.roll(day, "0D").equals(following(day)), "0D adjusts " + day);
            check(following.roll(day, "9D").equals(day.plusDays(9)), "days are not adjusted");
            check(following.roll(day, "2W").equals(following(day.plusDays(14))), "2W from " + day);
            var forward = day;
            var back = day;
            for (int n = 0; n < 3; n++) { forward = step(forward, 1); back = step(back, -1); }
            check(following.roll(day, "3B").equals(forward), "3B from " + day);
            check(following.roll(day, "-3B").equals(back), "-3B from " + day);
        }
        check(following.roll(d(2027, 1, 19), new MarketTenor("1IM")).equals(d(2027, 2, 17)), "1IM");
        check(following.roll(d(2027, 1, 1), new MarketTenor("0IM")).equals(d(2027, 1, 20)), "0IM");
        check(following.roll(d(2026, 1, 15), new MarketTenor("3M")).equals(following.roll(d(2026, 1, 15), "3M")), "market tenor 3M");
        var cds = new BusinessDayConvention("IMM_CDS");
        check(cds.roll(d(2027, 1, 1), new MarketTenor("1IM")).equals(cds.roll(d(2027, 1, 1), "1M")), "IMM_CDS rolls 1IM as 1M");
        for (var text : List.of("3Q", "M", "1.5M", "x", "1M "))
            throwsA(IllegalArgumentException.class, () -> following.roll(d(2026, 1, 1), text), "tenor '" + text + "'");
    }

    static void testFrn() {
        var frn = convention("FRN");
        var mf = convention("MODIFIED_FOLLOWING");
        var start = d(2026, 4, 30);  // the last business day of April
        check(frn.roll(start, "1M").equals(d(2026, 5, 29)), "FRN 1M");
        check(mf.roll(start, "1M").equals(d(2026, 5, 29)), "modified following 1M: 30 May is a Saturday");
        var june = d(2026, 5, 29);
        check(frn.roll(june, "1M").equals(d(2026, 6, 30)), "FRN keeps the last business day");
        check(mf.roll(june, "1M").equals(d(2026, 6, 29)), "modified following does not");
        check(frn.roll(start, "4M").equals(d(2026, 8, 28)), "FRN 4M");
        check(frn.roll(start, "-1M").equals(d(2026, 3, 31)), "FRN -1M");
        check(frn.roll(start, "5D").equals(start.plusDays(5)), "the month rule is for M and Y only");
    }

    static void testTheConventionKeepsItsCalendar() {
        Calendar.registerCalendar("KEPT", Calendar.fromHolidays(Weekend.SATURDAY_SUNDAY, List.of(d(2026, 8, 31))));
        var c = new BusinessDayConvention("FOLLOWING,KEPT");
        Calendar.unregisterCalendar("KEPT");
        System.gc();
        check(c.adjust(d(2026, 8, 31)).equals(d(2026, 9, 1)), "the calendar outlives its registration");
    }

    static class Wednesdays extends Calendar {
        @Override public boolean isBusinessDay(LocalDate day) { return day.getDayOfWeek() == DayOfWeek.WEDNESDAY; }
        @Override public boolean hasWeekends() { return true; }
        @Override public boolean hasHolidays() { return true; }
        @Override public boolean isWeekend(LocalDate day) { return day.getDayOfWeek() != DayOfWeek.WEDNESDAY; }
        @Override public LocalDate nextBusinessDay(LocalDate day) {
            day = day.plusDays(1);
            while (day.getDayOfWeek() != DayOfWeek.WEDNESDAY) day = day.plusDays(1);
            return day;
        }
        @Override public LocalDate previousBusinessDay(LocalDate day) {
            day = day.minusDays(1);
            while (day.getDayOfWeek() != DayOfWeek.WEDNESDAY) day = day.minusDays(1);
            return day;
        }
        @Override public LocalDate addBusinessDays(LocalDate day, int n) { throw new UnsupportedOperationException(); }
        @Override public int numberOfBusinessDays(LocalDate a, LocalDate b) { throw new UnsupportedOperationException(); }
    }

    static void testAScriptCalendarDecides() {
        Calendar.registerCalendar("WEDNESDAYS", new Wednesdays());
        try {
            check(new BusinessDayConvention("FOLLOWING,WEDNESDAYS").adjust(d(2026, 8, 31)).equals(d(2026, 9, 2)),
                "following on a Java calendar");
            check(new BusinessDayConvention("PRECEDING,WEDNESDAYS").adjust(d(2026, 8, 31)).equals(d(2026, 8, 26)),
                "preceding on a Java calendar");
        } finally {
            Calendar.unregisterCalendar("WEDNESDAYS");
        }
    }

    public static void main(String[] args) throws Exception {
        for (int n = 0; n < 730; n++) DAYS.add(d(2026, 1, 1).plusDays(n));
        Calendar.registerCalendar(CAL, holidays());
        Calendar.registerCalendar("AUSY", holidays());  // read by IMMAUD
        try {
            testOnlyTheConventionClassIsBound();
            testConstruction();
            testAdjust();
            testTheCasesTheRulesExistFor();
            testRoll();
            testFrn();
            testTheConventionKeepsItsCalendar();
            testAScriptCalendarDecides();
        } finally {
            Calendar.unregisterCalendar(CAL);
            Calendar.unregisterCalendar("AUSY");
        }
        System.out.println("ALL " + checks + " BUSINESS DAY CONVENTION CHECKS PASSED");
    }
}
