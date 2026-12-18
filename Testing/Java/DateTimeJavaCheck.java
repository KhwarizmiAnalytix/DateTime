// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

import java.time.LocalDate;
import java.util.List;
import khwarizmi.datetime.*;

public class DateTimeJavaCheck {
    static int checks = 0;
    static void check(boolean ok, String what) {
        checks++;
        if (!ok) throw new AssertionError(what);
        System.out.println("ok   " + what);
    }
    static LocalDate d(int y, int m, int day) { return LocalDate.of(y, m, day); }
    static Throwable thrown(Runnable r) {
        try { r.run(); } catch (Throwable t) { return t; }
        return null;
    }

    /** A convention written in Java: the C++ side calls back into it. */
    static class NextDay extends BusinessDayConvention {
        @Override public LocalDate adjust(LocalDate base) { return base.plusDays(1); }
    }

    public static void main(String[] args) {
        check(MarketTenor.fromString("DEC27").toString().equals("Z27"), "futures alias");
        check(MarketTenor.fromString("BOCT").monthBoundary(2027).equals(d(2027, 10, 1)), "named month");
        check(thrown(() -> MarketTenor.fromString("BOCT27")) != null, "reject fixed date as tenor");
        check(thrown(() -> MarketTenor.fromString("OCT")) != null, "reject bare month");
        var holidays = List.of(d(2026, 12, 25), d(2027, 1, 1));
        var cal = new CalendarSingle(Weekend.SATURDAY_SUNDAY, holidays);
        check(cal.weekendType() == Weekend.SATURDAY_SUNDAY, "weekend type round-trips");
        check(cal.dates().equals(holidays), "holidays round-trip: " + cal.dates());
        check(cal.hasHolidays() && cal.hasWeekends(), "has weekends and holidays");
        check(!cal.isBusinessDay(d(2026, 12, 25)), "Christmas is not a business day");
        check(!cal.isBusinessDay(d(2026, 12, 26)), "Saturday is not a business day");
        check(cal.isBusinessDay(d(2026, 12, 24)), "Dec 24 is a business day");
        check(cal.nextBusinessDay(d(2026, 12, 25)).equals(d(2026, 12, 28)), "next business day skips holiday and weekend");
        check(cal.previousBusinessDay(d(2027, 1, 1)).equals(d(2026, 12, 31)), "previous business day");
        check(cal.addBusinessDays(d(2026, 12, 24), 1).equals(d(2026, 12, 28)), "add 1 business day");
        check(cal.addBusinessDays(d(2026, 12, 28), -1).equals(d(2026, 12, 24)), "subtract 1 business day");

        var plain = new CalendarSingle(Weekend.SATURDAY_SUNDAY);
        // Counts against a day-by-day count in Java, over many windows (the count that once
        // came out 252 instead of 251 in a long run was of this kind).
        var testHolidays = List.of(d(2026, 1, 1), d(2026, 4, 3), d(2026, 4, 6), d(2026, 5, 25), d(2026, 7, 4),
            d(2026, 8, 31), d(2026, 12, 24), d(2026, 12, 25), d(2026, 12, 28), d(2026, 12, 29), d(2026, 12, 30),
            d(2026, 12, 31), d(2027, 1, 1), d(2027, 1, 4), d(2027, 3, 26), d(2027, 3, 27));
        var withHolidays = new CalendarSingle(Weekend.SATURDAY_SUNDAY, testHolidays);
        int windows = 0, wrong = 0;
        for (var cal2 : List.of(plain, withHolidays)) {
            for (int start = 0; start < 400; start += 7) {
                for (int len : new int[] {1, 5, 30, 100, 251, 363, 400}) {
                    var from = d(2026, 1, 1).plusDays(start);
                    var to = from.plusDays(len);
                    int expected = 0;
                    for (var day = from; day.isBefore(to); day = day.plusDays(1)) {
                        boolean weekend = day.getDayOfWeek().getValue() >= 6;
                        if (!weekend && !(cal2 == withHolidays && testHolidays.contains(day))) expected++;
                    }
                    windows++;
                    if (cal2.numberOfBusinessDays(from, to) != expected) wrong++;
                }
            }
        }
        check(wrong == 0, "business-day count matches a Java day-by-day count in " + windows + " windows");
        int jump = 0;
        for (int n = -60; n <= 60; n++) {
            var from = d(2026, 3, 1);
            var got = withHolidays.addBusinessDays(from, n);
            int step = n < 0 ? -1 : 1, left = Math.abs(n);
            var cur = from;
            while (left > 0) { cur = cur.plusDays(step); if (withHolidays.isBusinessDay(cur)) left--; }
            if (!got.equals(cur)) jump++;
        }
        check(jump == 0, "addBusinessDays matches a day-by-day walk for n = -60..60");
        System.out.println("info 2026-06-24..2027-06-22 with the test holidays: " + withHolidays.numberOfBusinessDays(d(2026, 6, 24), d(2027, 6, 22)));
        check(cal.numberOfBusinessDays(d(2027, 1, 4), d(2026, 12, 21)) == -cal.numberOfBusinessDays(d(2026, 12, 21), d(2027, 1, 4)), "reversed count is negated");

        // Combined calendars
        var sunday = new CalendarSingle(Weekend.SUNDAY);
        var seq = new CalendarSequence(List.of(cal, sunday));
        var uni = new CalendarUnion(List.of(cal, sunday));
        check(seq.calendars().size() == 2, "sequence keeps its members");
        check(!seq.isBusinessDay(d(2026, 12, 26)) && uni.isBusinessDay(d(2026, 12, 26)), "Saturday: sequence closed, union open");
        check(!uni.isBusinessDay(d(2026, 12, 27)), "Sunday closed in both: union closed");

        // Registry and text conventions
        CalendarRegistry.registerCalendar("JAVACHK", cal);
        check(CalendarRegistry.isRegistered("JAVACHK"), "calendar registered");
        var conv = BusinessDayConvention.fromString("MODFOLLOWING,JAVACHK");
        check(conv.adjust(d(2026, 12, 25)).equals(d(2026, 12, 28)), "MODFOLLOWING,JAVACHK moves Christmas to Monday");
        check(conv.toString().equals("MODFOLLOWING,JAVACHK"), "convention text round-trips");
        check(CalendarRegistry.fromString("JAVACHK+JAVACHK") instanceof CalendarSequence, "registry builds a sequence");
        CalendarRegistry.unregisterCalendar("JAVACHK");
        check(!CalendarRegistry.isRegistered("JAVACHK"), "calendar unregistered");

        // Day counts, and BUS/252 equality by content (the C++ change)
        var act = new DayCountFraction(DayCountFractionType.ACT_360);
        check(Math.abs(act.fraction(d(2026, 1, 1), d(2026, 7, 1)) - 181.0 / 360.0) < 1e-12, "ACT/360 fraction");
        check(act.equals(DayCountFraction.fromString("ACT/360")), "ACT/360 equals its text form");
        check(act.toString().equals("ACT/360"), "name is ACT/360");
        var copyOfCal = new CalendarSingle(Weekend.SATURDAY_SUNDAY, holidays);
        var bus = new DayCountFraction(DayCountFractionType.BUS_252, cal);
        var busCopy = new DayCountFraction(DayCountFractionType.BUS_252, copyOfCal);
        check(bus.equals(busCopy) && bus.hashCode() == busCopy.hashCode(), "BUS/252 with a content-equal calendar object is equal, same hash");
        check(!bus.equals(new DayCountFraction(DayCountFractionType.BUS_252, plain)), "BUS/252 with different holidays is not equal");
        check(!bus.equals(act), "BUS/252 differs from ACT/360");
        check(Math.abs(bus.fraction(d(2026, 12, 1), d(2027, 1, 4)) - busCopy.fraction(d(2026, 12, 1), d(2027, 1, 4))) < 1e-15, "both BUS/252 give the same fraction");

        // Errors map to Java exceptions
        Throwable bad = thrown(() -> DayCountFraction.fromString("NOPE/999"));
        check(bad != null, "unknown day count name throws: " + bad);
        bad = thrown(() -> new DayCountFraction(DayCountFractionType.BUS_252));
        check(bad != null, "BUS/252 without a calendar throws: " + bad);
        bad = thrown(() -> BusinessDayConvention.fromString("FOLLOWING,UNREGISTERED_X"));
        check(bad != null, "unregistered calendar in text throws: " + bad);

        // The C++ side calls back into Java
        var mine = new NextDay();
        check(mine.adjust(d(2026, 2, 10)).equals(d(2026, 2, 11)), "a Java convention runs");
        var holidayList = cal.dates();
        Throwable t = thrown(() -> holidayList.add(d(2027, 5, 1)));
        System.out.println("info dates() list mutation -> " + (t == null ? "allowed (a copy)" : t.getClass().getSimpleName()));
        check(cal.dates().equals(holidays), "calendar holidays unchanged after touching the returned list");

        System.out.println("ALL " + checks + " CHECKS PASSED");
    }
}
