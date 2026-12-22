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

    /** A calendar written in Java: the C++ side calls back into it. */
    static class EveryDay extends Calendar {
        @Override public boolean isBusinessDay(LocalDate day) { return true; }
        @Override public boolean hasWeekends() { return false; }
        @Override public boolean hasHolidays() { return false; }
        @Override public boolean isWeekend(LocalDate day) { return false; }
        @Override public LocalDate nextBusinessDay(LocalDate day) { return day; }
        @Override public LocalDate previousBusinessDay(LocalDate day) { return day; }
        @Override public LocalDate addBusinessDays(LocalDate day, int n) { return day.plusDays(n); }
        @Override public int numberOfBusinessDays(LocalDate a, LocalDate b) { return (int) (b.toEpochDay() - a.toEpochDay()); }
    }

    public static void main(String[] args) {
        check(MarketTenor.fromString("DEC27").toString().equals("Z27"), "futures alias");
        check(MarketTenor.fromString("BOCT").monthBoundary(2027).equals(d(2027, 10, 1)), "named month");
        check(thrown(() -> MarketTenor.fromString("BOCT27")) != null, "reject fixed date as tenor");
        check(thrown(() -> MarketTenor.fromString("OCT")) != null, "reject bare month");
        var holidays = List.of(d(2026, 12, 25), d(2027, 1, 1));
        var cal = Calendar.fromHolidays(Weekend.SATURDAY_SUNDAY, holidays);
        check(cal.hasHolidays() && cal.hasWeekends(), "has weekends and holidays");
        check(!cal.isBusinessDay(d(2026, 12, 25)), "Christmas is not a business day");
        check(!cal.isBusinessDay(d(2026, 12, 26)), "Saturday is not a business day");
        check(cal.isBusinessDay(d(2026, 12, 24)), "Dec 24 is a business day");
        check(cal.nextBusinessDay(d(2026, 12, 25)).equals(d(2026, 12, 28)), "next business day skips holiday and weekend");
        check(cal.previousBusinessDay(d(2027, 1, 1)).equals(d(2026, 12, 31)), "previous business day");
        check(cal.addBusinessDays(d(2026, 12, 24), 1).equals(d(2026, 12, 28)), "add 1 business day");
        check(cal.addBusinessDays(d(2026, 12, 28), -1).equals(d(2026, 12, 24)), "subtract 1 business day");

        var plain = Calendar.fromHolidays(Weekend.SATURDAY_SUNDAY);
        // Counts against a day-by-day count in Java, over many windows (the count that once
        // came out 252 instead of 251 in a long run was of this kind).
        var testHolidays = List.of(d(2026, 1, 1), d(2026, 4, 3), d(2026, 4, 6), d(2026, 5, 25), d(2026, 7, 4),
            d(2026, 8, 31), d(2026, 12, 24), d(2026, 12, 25), d(2026, 12, 28), d(2026, 12, 29), d(2026, 12, 30),
            d(2026, 12, 31), d(2027, 1, 1), d(2027, 1, 4), d(2027, 3, 26), d(2027, 3, 27));
        var withHolidays = Calendar.fromHolidays(Weekend.SATURDAY_SUNDAY, testHolidays);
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

        // Registered and combined calendars: Calendar is the only calendar class
        for (var hidden : List.of("CalendarSingle", "CalendarSequence", "CalendarUnion", "CalendarRegistry",
                "CalendarDates", "CalendarGenerator", "BusinessDayConventionFromConvention", "DayCountFractionType")) {
            boolean found = true;
            try { Class.forName("khwarizmi.datetime." + hidden); } catch (ClassNotFoundException e) { found = false; }
            check(!found, hidden + " is not bound");
        }
        Calendar.registerCalendar("JAVACHK", cal);
        Calendar.registerCalendar("SUNDAYS", Calendar.fromHolidays(Weekend.SUNDAY));
        check(Calendar.isRegistered("JAVACHK"), "calendar registered");
        var seq = Calendar.fromString("JAVACHK+SUNDAYS");
        var uni = Calendar.fromString("JAVACHK~SUNDAYS");
        check(!seq.isBusinessDay(d(2026, 12, 26)) && uni.isBusinessDay(d(2026, 12, 26)), "Saturday: sequence closed, union open");
        check(!uni.isBusinessDay(d(2026, 12, 27)), "Sunday closed in both: union closed");
        var conv = new BusinessDayConvention("MODFOLLOWING,JAVACHK");
        check(conv.adjust(d(2026, 12, 25)).equals(d(2026, 12, 28)), "MODFOLLOWING,JAVACHK moves Christmas to Monday");
        check(conv.toString().equals("MODFOLLOWING,JAVACHK"), "convention text round-trips");
        check(BusinessDayConvention.fromString("MODFOLLOWING,JAVACHK").adjust(d(2026, 12, 25)).equals(d(2026, 12, 28)),
            "fromString builds the same convention");
        Calendar.unregisterCalendar("JAVACHK");
        Calendar.unregisterCalendar("SUNDAYS");
        check(!Calendar.isRegistered("JAVACHK"), "calendar unregistered");

        // Day counts, made from their text, and BUS/252 equality by content
        var act = new DayCountFraction("ACT/360");
        check(Math.abs(act.fraction(d(2026, 1, 1), d(2026, 7, 1)) - 181.0 / 360.0) < 1e-12, "ACT/360 fraction");
        check(act.equals(DayCountFraction.fromString("ACT/360")), "ACT/360 equals its text form");
        check(act.toString().equals("ACT/360"), "name is ACT/360");
        var copyOfCal = Calendar.fromHolidays(Weekend.SATURDAY_SUNDAY, holidays);
        Calendar.registerCalendar("DCF_CAL", cal);
        Calendar.registerCalendar("DCF_COPY", copyOfCal);
        Calendar.registerCalendar("DCF_PLAIN", plain);
        var bus = new DayCountFraction("BUS/252,DCF_CAL");
        var busCopy = new DayCountFraction("BUS/252,DCF_COPY");
        check(bus.toString().equals("BUS/252,DCF_CAL"), "the text gives the day count and its calendar");
        check(bus.equals(DayCountFraction.fromString(bus.toString())), "BUS/252 reads back from its text");
        check(bus.equals(busCopy) && bus.hashCode() == busCopy.hashCode(), "BUS/252 with a content-equal calendar is equal, same hash");
        check(!bus.equals(new DayCountFraction("BUS/252,DCF_PLAIN")), "BUS/252 with different holidays is not equal");
        check(!bus.equals(act), "BUS/252 differs from ACT/360");
        check(Math.abs(bus.fraction(d(2026, 12, 1), d(2027, 1, 4)) - busCopy.fraction(d(2026, 12, 1), d(2027, 1, 4))) < 1e-15, "both BUS/252 give the same fraction");
        Calendar.unregisterCalendar("DCF_CAL");
        Calendar.unregisterCalendar("DCF_COPY");
        Calendar.unregisterCalendar("DCF_PLAIN");

        // Errors map to Java exceptions
        Throwable bad = thrown(() -> DayCountFraction.fromString("NOPE/999"));
        check(bad != null, "unknown day count name throws: " + bad);
        bad = thrown(() -> new DayCountFraction("BUS/252"));
        check(bad != null, "BUS/252 without a calendar throws: " + bad);
        bad = thrown(() -> new BusinessDayConvention("FOLLOWING,UNREGISTERED_X"));
        check(bad instanceof IllegalArgumentException, "unregistered calendar in text throws: " + bad);
        bad = thrown(() -> Calendar.fromString("UNREGISTERED_X"));
        check(bad instanceof IllegalArgumentException, "unregistered calendar name throws: " + bad);

        // The C++ side calls back into Java
        Calendar.registerCalendar("EVERY_DAY", new EveryDay());
        try {
            var following = new BusinessDayConvention("FOLLOWING,EVERY_DAY");
            check(following.adjust(d(2026, 12, 26)).equals(d(2026, 12, 26)), "a Java calendar decides");
            check(Calendar.fromString("EVERY_DAY+EVERY_DAY").isBusinessDay(d(2026, 12, 26)), "C++ combines Java calendars");
        } finally {
            Calendar.unregisterCalendar("EVERY_DAY");
        }

        System.out.println("ALL " + checks + " CHECKS PASSED");
    }
}
