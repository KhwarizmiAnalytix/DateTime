// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

import java.time.DayOfWeek;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.EnumMap;
import java.util.EnumSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.function.UnaryOperator;
import khwarizmi.datetime.*;

/**
 * Every business day convention named by an enum, through the Java binding: ctest runs it as
 * DateTime.bindings.java.BusinessDayConventionJavaCheck. BusinessDayConventionType lists the
 * conventions and BusinessDayConventionFromConvention applies one to a calendar. Text names them as
 * well, but only with a calendar registered under a name; the enum takes the calendar object itself.
 * Every expected date comes from java.time, never from the library, and every day of two years is
 * adjusted by every convention.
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

    static final BusinessDayConventionType T_UNADJUSTED = BusinessDayConventionType.UNADJUSTED;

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

    static final Map<BusinessDayConventionType, UnaryOperator<LocalDate>> REFERENCE = new EnumMap<>(BusinessDayConventionType.class);
    static {
        REFERENCE.put(BusinessDayConventionType.UNADJUSTED, day -> day);
        REFERENCE.put(BusinessDayConventionType.FOLLOWING, BusinessDayConventionJavaCheck::following);
        REFERENCE.put(BusinessDayConventionType.PRECEDING, BusinessDayConventionJavaCheck::preceding);
        REFERENCE.put(BusinessDayConventionType.MODIFIED_FOLLOWING, BusinessDayConventionJavaCheck::modFollowing);
        REFERENCE.put(BusinessDayConventionType.MODIFIED_PRECEDING, BusinessDayConventionJavaCheck::modPreceding);
        REFERENCE.put(BusinessDayConventionType.NEAREST_FOLLOWING, BusinessDayConventionJavaCheck::nearestFollowing);
        REFERENCE.put(BusinessDayConventionType.NEAREST_PRECEDING, BusinessDayConventionJavaCheck::nearestPreceding);
        REFERENCE.put(BusinessDayConventionType.LAST_DAY, BusinessDayConventionJavaCheck::monthEnd);
        REFERENCE.put(BusinessDayConventionType.FIRST_DAY, BusinessDayConventionJavaCheck::monthStart);
        REFERENCE.put(BusinessDayConventionType.LAST_BUSINESS_DAY, BusinessDayConventionJavaCheck::lastBusinessDay);
        REFERENCE.put(BusinessDayConventionType.FIRST_BUSINESS_DAY, BusinessDayConventionJavaCheck::firstBusinessDay);
        REFERENCE.put(BusinessDayConventionType.IMM, BusinessDayConventionJavaCheck::imm);
        REFERENCE.put(BusinessDayConventionType.IMM_CDS, BusinessDayConventionJavaCheck::immCds);
        REFERENCE.put(BusinessDayConventionType.IMMAUD, BusinessDayConventionJavaCheck::immAud);
        REFERENCE.put(BusinessDayConventionType.IMMNZD, BusinessDayConventionJavaCheck::immNzd);
        REFERENCE.put(BusinessDayConventionType.FRN, BusinessDayConventionJavaCheck::modFollowing);
        REFERENCE.put(BusinessDayConventionType.SFE, BusinessDayConventionJavaCheck::sfe);
        REFERENCE.put(BusinessDayConventionType.TBILL, BusinessDayConventionJavaCheck::tbill);
        REFERENCE.put(BusinessDayConventionType.MODIFIED_FOLLOWING_BI_MONTHLY, BusinessDayConventionJavaCheck::biMonthly);
    }

    static final Set<BusinessDayConventionType> NEEDS_CALENDAR = EnumSet.of(
        BusinessDayConventionType.FOLLOWING, BusinessDayConventionType.PRECEDING,
        BusinessDayConventionType.MODIFIED_FOLLOWING, BusinessDayConventionType.MODIFIED_PRECEDING,
        BusinessDayConventionType.NEAREST_FOLLOWING, BusinessDayConventionType.NEAREST_PRECEDING,
        BusinessDayConventionType.LAST_BUSINESS_DAY, BusinessDayConventionType.FIRST_BUSINESS_DAY,
        BusinessDayConventionType.FRN, BusinessDayConventionType.TBILL,
        BusinessDayConventionType.MODIFIED_FOLLOWING_BI_MONTHLY);

    /**
     * The conventions that text names, with the text. IMMCAD and IMMAUD are left out: text takes
     * their calendars from the registry, under the names GBLO, CATO, CAMO and AUSY.
     */
    static final Map<BusinessDayConventionType, String> TEXT = new EnumMap<>(BusinessDayConventionType.class);
    static {
        TEXT.put(BusinessDayConventionType.UNADJUSTED, "NONE");
        TEXT.put(BusinessDayConventionType.FOLLOWING, "FOLLOWING," + CAL);
        TEXT.put(BusinessDayConventionType.PRECEDING, "PRECEDING," + CAL);
        TEXT.put(BusinessDayConventionType.MODIFIED_FOLLOWING, "MODFOLLOWING," + CAL);
        TEXT.put(BusinessDayConventionType.MODIFIED_PRECEDING, "MODPRECEDING," + CAL);
        TEXT.put(BusinessDayConventionType.NEAREST_FOLLOWING, "NEAREST_FOLLOWING," + CAL);
        TEXT.put(BusinessDayConventionType.NEAREST_PRECEDING, "NEAREST_PRECEDING," + CAL);
        TEXT.put(BusinessDayConventionType.LAST_DAY, "EOM");
        TEXT.put(BusinessDayConventionType.FIRST_DAY, "FIRST_DAY");
        TEXT.put(BusinessDayConventionType.LAST_BUSINESS_DAY, "LAST_BUSINESS_DAY," + CAL);
        TEXT.put(BusinessDayConventionType.FIRST_BUSINESS_DAY, "FIRST_BUSINESS_DAY," + CAL);
        TEXT.put(BusinessDayConventionType.MODIFIED_FOLLOWING_BI_MONTHLY, "MODIFIED_FOLLOWING_BI_MONTHLY," + CAL);
        TEXT.put(BusinessDayConventionType.SFE, "SFE");
        TEXT.put(BusinessDayConventionType.TBILL, "TBILL," + CAL);
        TEXT.put(BusinessDayConventionType.IMM, "IMM");
        TEXT.put(BusinessDayConventionType.IMM_CDS, "IMM_CDS");
        TEXT.put(BusinessDayConventionType.IMMNZD, "IMMNZD");
        TEXT.put(BusinessDayConventionType.FRN, "FRN," + CAL);
    }

    static LocalDate addMonths(LocalDate day, int months) { return day.plusMonths(months); }

    static CalendarSingle holidays() { return new CalendarSingle(Weekend.SATURDAY_SUNDAY, HOLIDAYS); }

    static BusinessDayConventionFromConvention convention(BusinessDayConventionType type) {
        return new BusinessDayConventionFromConvention(type, holidays());
    }

    // ---- the enum ----

    static void testTheEnum() {
        var expected = List.of(
            "UNADJUSTED", "FOLLOWING", "PRECEDING", "MODIFIED_FOLLOWING", "MODIFIED_PRECEDING", "NEAREST_FOLLOWING",
            "NEAREST_PRECEDING", "LAST_DAY", "FIRST_DAY", "LAST_BUSINESS_DAY", "FIRST_BUSINESS_DAY", "IMM", "IMMCAD",
            "IMM_CDS", "IMMAUD", "IMMNZD", "FRN", "SFE", "TBILL", "MODIFIED_FOLLOWING_BI_MONTHLY");
        var found = new ArrayList<String>();
        for (var type : BusinessDayConventionType.values())
            if (type != BusinessDayConventionType.INVALID) found.add(type.name());
        check(found.equals(expected), "the enum lists every convention in order: " + found);
        for (int i = 0; i < expected.size(); i++)
            check(BusinessDayConventionType.valueOf(expected.get(i)).value() == i, expected.get(i) + " is " + i);
        check(BusinessDayConventionType.INVALID.value() == -1, "INVALID is -1");
        check(BusinessDayConventionType.fromValue(19) == BusinessDayConventionType.MODIFIED_FOLLOWING_BI_MONTHLY, "from 19");
        for (var type : BusinessDayConventionType.values())
            if (type != BusinessDayConventionType.INVALID)
                check(BusinessDayConventionFromConvention.requiresCalendar(type) == NEEDS_CALENDAR.contains(type),
                    type + " needs a calendar: " + NEEDS_CALENDAR.contains(type));
        check(!BusinessDayConventionFromConvention.requiresCalendar(BusinessDayConventionType.IMMCAD), "IMMCAD needs none");
    }

    // ---- construction ----

    static void testConstruction() {
        var plain = new BusinessDayConventionFromConvention();
        check(plain.convention() == T_UNADJUSTED, "default is unadjusted");
        check(plain.adjust(d(2026, 8, 31)).equals(d(2026, 8, 31)), "unadjusted leaves a holiday");
        check(plain.adjust(d(2026, 8, 30)).equals(d(2026, 8, 30)), "unadjusted leaves a Sunday");
        check(new BusinessDayConventionFromConvention(BusinessDayConventionType.LAST_DAY).adjust(d(2026, 2, 3)).equals(d(2026, 2, 28)),
            "a convention without a calendar");

        var follow = convention(BusinessDayConventionType.FOLLOWING);
        check(follow instanceof BusinessDayConvention, "it is a business day convention");
        check(follow.convention() == BusinessDayConventionType.FOLLOWING, "convention() reads back");

        for (var type : NEEDS_CALENDAR) {
            throwsA(IllegalArgumentException.class, () -> new BusinessDayConventionFromConvention(type), type + " without a calendar");
            throwsA(IllegalArgumentException.class, () -> new BusinessDayConventionFromConvention(type, null), type + " with null");
        }
        throwsA(IllegalArgumentException.class, () -> new BusinessDayConventionFromConvention(BusinessDayConventionType.INVALID),
            "INVALID");
        throwsA(IllegalArgumentException.class, () -> new BusinessDayConventionFromConvention(BusinessDayConventionType.INVALID, holidays()),
            "INVALID with a calendar");

        var union = new CalendarUnion(List.of(new CalendarSingle(Weekend.SATURDAY_SUNDAY, List.of(d(2026, 8, 31)))));
        check(new BusinessDayConventionFromConvention(BusinessDayConventionType.FOLLOWING, union).adjust(d(2026, 8, 31)).equals(d(2026, 9, 1)),
            "any kind of calendar works");
    }

    // ---- what each convention does, on every day of two years ----

    static void testAdjust() {
        for (var entry : REFERENCE.entrySet()) {
            var type = entry.getKey();
            var c = convention(type);
            check(c.convention() == type, type + " reads back");
            for (var day : DAYS) {
                var got = c.adjust(day);
                var want = entry.getValue().apply(day);
                check(got.equals(want), type + " adjusts " + day + " to " + want + " (got " + got + ")");
            }
        }
        for (var type : List.of(BusinessDayConventionType.UNADJUSTED, BusinessDayConventionType.LAST_DAY,
                BusinessDayConventionType.FIRST_DAY, BusinessDayConventionType.IMM, BusinessDayConventionType.IMM_CDS,
                BusinessDayConventionType.IMMNZD, BusinessDayConventionType.SFE)) {
            var with = convention(type);
            var without = new BusinessDayConventionFromConvention(type);
            for (var day : DAYS)
                check(with.adjust(day).equals(without.adjust(day)), type + " ignores an unneeded calendar on " + day);
        }
        var cad = new BusinessDayConventionFromConvention(BusinessDayConventionType.IMMCAD);
        var cadWithCalendar = convention(BusinessDayConventionType.IMMCAD);
        for (var day : DAYS) {
            check(cad.adjust(day).equals(twoWeekdaysBefore(imm(day))), "IMMCAD on " + day);
            check(cadWithCalendar.adjust(day).equals(preceding(twoWeekdaysBefore(imm(day)))), "IMMCAD with a calendar on " + day);
        }
    }

    static void testTheCasesTheRulesExistFor() {
        var holiday = d(2026, 8, 31);
        var saturday = d(2026, 8, 29);
        check(convention(BusinessDayConventionType.FOLLOWING).adjust(saturday).equals(d(2026, 9, 1)), "following");
        check(convention(BusinessDayConventionType.MODIFIED_FOLLOWING).adjust(saturday).equals(d(2026, 8, 28)), "modified following");
        check(convention(BusinessDayConventionType.FRN).adjust(holiday).equals(d(2026, 8, 28)), "FRN");
        check(convention(BusinessDayConventionType.PRECEDING).adjust(holiday).equals(d(2026, 8, 28)), "preceding");
        check(convention(BusinessDayConventionType.MODIFIED_PRECEDING).adjust(d(2026, 8, 1)).equals(d(2026, 8, 3)), "modified preceding");
        check(convention(BusinessDayConventionType.NEAREST_PRECEDING).adjust(holiday).equals(d(2026, 9, 1)), "nearest preceding");
        check(convention(BusinessDayConventionType.LAST_BUSINESS_DAY).adjust(d(2026, 8, 3)).equals(d(2026, 8, 28)), "last business day");
        check(convention(BusinessDayConventionType.FIRST_BUSINESS_DAY).adjust(d(2026, 8, 20)).equals(d(2026, 8, 3)), "first business day");
        check(convention(BusinessDayConventionType.SFE).adjust(d(2026, 8, 3)).equals(d(2026, 8, 14)), "SFE: second Friday");
        // Monday 25 May is a holiday: the bill is on Tuesday
        check(convention(BusinessDayConventionType.TBILL).adjust(d(2026, 5, 27)).equals(d(2026, 5, 26)), "TBILL after a Monday holiday");
        check(convention(BusinessDayConventionType.TBILL).adjust(d(2026, 5, 22)).equals(d(2026, 5, 18)), "TBILL on a Monday");
        check(convention(BusinessDayConventionType.TBILL).adjust(d(2026, 5, 6)).equals(d(2026, 5, 4)), "TBILL");
        // 15 May is a holiday: Monday 18 May would leave the first half of the month
        check(convention(BusinessDayConventionType.MODIFIED_FOLLOWING_BI_MONTHLY).adjust(d(2026, 5, 15)).equals(d(2026, 5, 14)), "bi-monthly");
        check(convention(BusinessDayConventionType.IMMNZD).adjust(d(2026, 9, 1)).equals(d(2026, 9, 16)), "IMMNZD: the 9th is a Wednesday");
    }

    static void testTextAndEnumAgree() {
        for (var entry : TEXT.entrySet()) {
            var fromText = BusinessDayConvention.fromString(entry.getValue());
            var fromEnum = convention(entry.getKey());
            for (var day : DAYS)
                check(fromText.adjust(day).equals(fromEnum.adjust(day)), entry.getValue() + " and " + entry.getKey() + " agree on " + day);
        }
    }

    // ---- tenors: roll, next, previous, advance ----

    static void testRoll() {
        var kinds = Map.of(
            BusinessDayConventionType.FOLLOWING, (UnaryOperator<LocalDate>) BusinessDayConventionJavaCheck::following,
            BusinessDayConventionType.PRECEDING, (UnaryOperator<LocalDate>) BusinessDayConventionJavaCheck::preceding,
            BusinessDayConventionType.MODIFIED_FOLLOWING, (UnaryOperator<LocalDate>) BusinessDayConventionJavaCheck::modFollowing,
            BusinessDayConventionType.NEAREST_FOLLOWING, (UnaryOperator<LocalDate>) BusinessDayConventionJavaCheck::nearestFollowing);
        var months = Map.of("1M", 1, "3M", 3, "-2M", -2, "1Y", 12, "-1Y", -12);
        for (var kind : kinds.entrySet()) {
            var c = convention(kind.getKey());
            for (int i = 0; i < DAYS.size(); i += 7)
                for (var m : months.entrySet())
                    check(c.roll(DAYS.get(i), m.getKey()).equals(kind.getValue().apply(addMonths(DAYS.get(i), m.getValue()))),
                        kind.getKey() + " rolls " + DAYS.get(i) + " by " + m.getKey());
        }
        var following = convention(BusinessDayConventionType.FOLLOWING);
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
        var cds = new BusinessDayConventionFromConvention(BusinessDayConventionType.IMM_CDS);
        check(cds.roll(d(2027, 1, 1), new MarketTenor("1IM")).equals(cds.roll(d(2027, 1, 1), "1M")), "IMM_CDS rolls 1IM as 1M");
        for (var text : List.of("3Q", "M", "1.5M", "x", "1M "))
            throwsA(IllegalArgumentException.class, () -> following.roll(d(2026, 1, 1), text), "tenor '" + text + "'");
    }

    static void testFrn() {
        var frn = convention(BusinessDayConventionType.FRN);
        var mf = convention(BusinessDayConventionType.MODIFIED_FOLLOWING);
        var start = d(2026, 4, 30);  // the last business day of April
        check(frn.roll(start, "1M").equals(d(2026, 5, 29)), "FRN 1M");
        check(mf.roll(start, "1M").equals(d(2026, 5, 29)), "modified following 1M: 30 May is a Saturday");
        var june = d(2026, 5, 29);
        check(frn.roll(june, "1M").equals(d(2026, 6, 30)), "FRN keeps the last business day");
        check(mf.roll(june, "1M").equals(d(2026, 6, 29)), "modified following does not");
        check(frn.roll(start, "4M").equals(d(2026, 8, 28)), "FRN 4M");
        check(frn.roll(start, "-1M").equals(d(2026, 3, 31)), "FRN -1M");
        check(frn.roll(start, "5D").equals(start.plusDays(5)), "the month rule is for M and Y only");

        check(frn.next(start, "1M").equals(d(2026, 5, 29)), "next");
        check(frn.next(d(2026, 5, 29), "1M").equals(d(2026, 6, 30)), "next again");
        check(frn.next(d(2026, 6, 30), "3M").equals(d(2026, 9, 30)), "next 3M");
        check(frn.previous(d(2026, 6, 30), "1M").equals(d(2026, 5, 29)), "previous");
        check(frn.previous(d(2026, 5, 29), "1M").equals(d(2026, 4, 30)), "previous again");
        check(frn.advance(start, "1M").equals(frn.next(start, "1M")), "advance forward");
        check(frn.advance(d(2026, 6, 30), "-1M").equals(frn.previous(d(2026, 6, 30), "1M")), "advance back");
        var day = start;
        for (int month = 5; month <= 10; month++) {
            day = frn.next(day, "1M");
            check(day.equals(lastBusinessDay(d(2026, month, 1))), "the chain ends month " + month + " on its last business day");
        }

        var sfe = convention(BusinessDayConventionType.SFE);
        check(sfe.next(d(2026, 8, 14), "1W").equals(d(2026, 9, 11)), "SFE next by a week");
        check(sfe.next(d(2026, 8, 14), "1M").equals(d(2026, 9, 11)), "SFE next by a month");
        check(sfe.previous(d(2026, 8, 14), "1M").equals(d(2026, 7, 10)), "SFE previous");

        for (var text : List.of("0D", "0M", "-1M", "3B", "-3B"))
            throwsA(IllegalArgumentException.class, () -> frn.next(start, text), "next " + text);
        for (var text : List.of("0D", "0M"))
            throwsA(IllegalArgumentException.class, () -> frn.previous(start, text), "previous " + text);
        throwsA(IllegalArgumentException.class, () -> frn.advance(start, "0M"), "advance by nothing");

        var cds = convention(BusinessDayConventionType.IMM_CDS);
        check(cds.next(d(2026, 3, 20), "3M").equals(d(2026, 6, 20)), "IMM_CDS next");
        throwsA(IllegalArgumentException.class, () -> cds.previous(d(2026, 6, 20), "1M"), "IMM_CDS only moves forward");
    }

    static void testTheConventionKeepsItsCalendar() {
        var calendar = new CalendarSingle(Weekend.SATURDAY_SUNDAY, List.of(d(2026, 8, 31)));
        var c = new BusinessDayConventionFromConvention(BusinessDayConventionType.FOLLOWING, calendar);
        calendar = null;
        System.gc();
        check(c.adjust(d(2026, 8, 31)).equals(d(2026, 9, 1)), "the calendar outlives its variable");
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
        check(new BusinessDayConventionFromConvention(BusinessDayConventionType.FOLLOWING, new Wednesdays())
            .adjust(d(2026, 8, 31)).equals(d(2026, 9, 2)), "following on a Java calendar");
        check(new BusinessDayConventionFromConvention(BusinessDayConventionType.PRECEDING, new Wednesdays())
            .adjust(d(2026, 8, 31)).equals(d(2026, 8, 26)), "preceding on a Java calendar");
    }

    public static void main(String[] args) throws Exception {
        for (int n = 0; n < 730; n++) DAYS.add(d(2026, 1, 1).plusDays(n));
        CalendarRegistry.registerCalendar(CAL, holidays());
        try {
            testTheEnum();
            testConstruction();
            testAdjust();
            testTheCasesTheRulesExistFor();
            testTextAndEnumAgree();
            testRoll();
            testFrn();
            testTheConventionKeepsItsCalendar();
            testAScriptCalendarDecides();
        } finally {
            CalendarRegistry.unregisterCalendar(CAL);
        }
        System.out.println("ALL " + checks + " BUSINESS DAY CONVENTION CHECKS PASSED");
    }
}
