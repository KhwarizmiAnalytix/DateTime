// SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
package datetime.reference;

import com.opengamma.strata.basics.date.BusinessDayConvention;
import com.opengamma.strata.basics.date.DayCount;
import com.opengamma.strata.basics.date.HolidayCalendar;
import com.opengamma.strata.basics.date.HolidayCalendarId;
import com.opengamma.strata.basics.date.ImmutableHolidayCalendar;
import com.opengamma.strata.basics.schedule.Frequency;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.DayOfWeek;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Random;

/** An independent oracle: expected fractions and adjusted dates come only from Strata. */
public final class StrataReference {
  private record Mapping(String cpp, String strata) {}
  private record Pair(LocalDate start, LocalDate end) {}
  private record CalendarCase(String name, String cppWeekend, HolidayCalendar calendar,
                              List<LocalDate> holidays) {}

  private static final List<Mapping> DAY_COUNTS = List.of(
      new Mapping("ACT_365", "Act/365F"),
      new Mapping("ACT_360", "Act/360"),
      new Mapping("ACT_ACT", "Act/Act ISDA"),
      new Mapping("B_30_360", "30/360 ISDA"),
      new Mapping("B_30E_360", "30E/360"),
      new Mapping("FIXED_360", "Act/360"),
      new Mapping("B_30_360_1", "30/360 ISDA"),
      new Mapping("ACT_365_25", "Act/365.25"),
      new Mapping("ACT_365_A", "Act/365 Actual"),
      new Mapping("NL_365", "NL/365"),
      new Mapping("ACT_364", "Act/364"),
      // Strata documents 30E/360 as 30/360 ISMA.
      new Mapping("ISMA", "30E/360"),
      new Mapping("B_30G_360", "30E+/360"),
      new Mapping("ACT_1230D", "Act/360"),
      new Mapping("B_30U_360", "30U/360 EOM"),
      new Mapping("B_1_1", "1/1"),
      new Mapping("ACT_ACT_AFB", "Act/Act AFB"),
      new Mapping("B_30E_360_ISDA", "30E/360 ISDA"),
      new Mapping("ACT_365L", "Act/365L"),
      new Mapping("B_30U_360_NOEOM", "30U/360"),
      new Mapping("NL_360", "NL/360"));

  private static final List<Mapping> BUSINESS_DAYS = List.of(
      new Mapping("UNADJUSTED", "NoAdjust"),
      new Mapping("FOLLOWING", "Following"),
      new Mapping("PRECEDING", "Preceding"),
      new Mapping("MODIFIED_FOLLOWING", "ModifiedFollowing"),
      new Mapping("MODIFIED_PRECEDING", "ModifiedPreceding"),
      new Mapping("NEAREST_FOLLOWING", "Nearest"));

  private static int packed(LocalDate date) {
    return date.getYear() * 10000 + date.getMonthValue() * 100 + date.getDayOfMonth();
  }

  private static List<Pair> periods() {
    LinkedHashSet<Pair> pairs = new LinkedHashSet<>();
    // All February endpoints, 30/31 rules, year boundaries and Gregorian centuries.
    for (int year : new int[]{1900, 2000, 2023, 2024, 2100}) {
      LocalDate feb = LocalDate.of(year, 2, 1).withDayOfMonth(LocalDate.of(year, 2, 1).lengthOfMonth());
      pairs.add(new Pair(feb.minusDays(1), feb));
      pairs.add(new Pair(feb, feb.plusDays(1)));
      pairs.add(new Pair(feb.minusMonths(1), feb));
      pairs.add(new Pair(feb, LocalDate.of(year, 3, 31)));
      pairs.add(new Pair(feb, feb.plusYears(1)));
      pairs.add(new Pair(LocalDate.of(year, 1, 1), LocalDate.of(year + 1, 1, 1)));
      pairs.add(new Pair(LocalDate.of(year, 12, 31), LocalDate.of(year + 1, 1, 1)));
    }
    pairs.add(new Pair(LocalDate.of(2003, 2, 28), LocalDate.of(2004, 2, 29)));
    pairs.add(new Pair(LocalDate.of(2004, 2, 29), LocalDate.of(2008, 2, 29)));
    pairs.add(new Pair(LocalDate.of(2004, 2, 28), LocalDate.of(2008, 2, 29)));
    pairs.add(new Pair(LocalDate.of(2024, 1, 31), LocalDate.of(2024, 3, 31)));
    pairs.add(new Pair(LocalDate.of(2024, 3, 1), LocalDate.of(2024, 4, 1)));
    Random random = new Random(20261121L);
    LocalDate epoch = LocalDate.of(1899, 1, 1);
    for (int i = 0; i < 32; ++i) {
      LocalDate start = epoch.plusDays(random.nextInt(74000));
      pairs.add(new Pair(start, start.plusDays(1 + random.nextInt(3000))));
    }
    List<Pair> result = new ArrayList<>();
    for (Pair pair : pairs) {
      result.add(pair);
      result.add(new Pair(pair.end, pair.start));
    }
    for (LocalDate date : List.of(LocalDate.of(2023, 2, 28), LocalDate.of(2024, 2, 29),
                                  LocalDate.of(2024, 1, 31), LocalDate.of(2024, 6, 15))) {
      result.add(new Pair(date, date));
    }
    return result;
  }

  private static DayCount.ScheduleInfo schedule(LocalDate end) {
    return new DayCount.ScheduleInfo() {
      // Match DateTime's non-annual ACT/365L behavior; no annual equivalence is claimed.
      public Frequency getFrequency() { return Frequency.P6M; }
      public LocalDate getPeriodEndDate(LocalDate date) { return end; }
      // DateTime cannot express the maturity exception in 30E/360 ISDA.
      public LocalDate getEndDate() { return end.plusYears(1); }
      public boolean isEndOfMonthConvention() { return false; }
    };
  }

  private static String header(String version) {
    return "// Generated by Scripts/strata_reference.py; do not edit.\n"
        + "// Oracle: com.opengamma.strata:strata-basics:" + version + "; seed=20261121.\n"
        + "// Source: https://github.com/OpenGamma/Strata/tree/v" + version + "\n"
        + "// All rows are checked by the default C++ suite; see ../README.md.\n";
  }

  private static void write(Path directory, String name, StringBuilder contents) throws IOException {
    Files.writeString(directory.resolve(name), contents, StandardCharsets.UTF_8);
  }

  public static void main(String[] args) throws IOException {
    Path output = Path.of(args[0]);
    String version = args[1];
    if (!version.equals(DayCount.class.getPackage().getImplementationVersion())) {
      throw new IllegalStateException("Strata runtime version does not match pinned version " + version);
    }
    Files.createDirectories(output);
    List<LocalDate> holidays = List.of(
        LocalDate.of(2023, 12, 25), LocalDate.of(2023, 12, 26), LocalDate.of(2024, 1, 1),
        LocalDate.of(2024, 2, 28), LocalDate.of(2024, 2, 29), LocalDate.of(2024, 3, 1),
        LocalDate.of(2024, 3, 29), LocalDate.of(2024, 4, 1), LocalDate.of(2024, 5, 6),
        LocalDate.of(2024, 5, 15), LocalDate.of(2024, 12, 25), LocalDate.of(2024, 12, 26),
        LocalDate.of(2025, 1, 1));
    List<CalendarCase> calendars = List.of(
        new CalendarCase("NoHolidays", "NONE", HolidayCalendarId.of("NoHolidays").resolve(
            com.opengamma.strata.basics.ReferenceData.standard()), List.of()),
        new CalendarCase("SatSun", "SATURDAY_SUNDAY", HolidayCalendarId.of("Sat/Sun").resolve(
            com.opengamma.strata.basics.ReferenceData.standard()), List.of()),
        new CalendarCase("FriSat", "FRIDAY_SATURDAY", HolidayCalendarId.of("Fri/Sat").resolve(
            com.opengamma.strata.basics.ReferenceData.standard()), List.of()),
        new CalendarCase("Synthetic", "SATURDAY_SUNDAY", ImmutableHolidayCalendar.of(
            HolidayCalendarId.of("Synthetic"), holidays, DayOfWeek.SATURDAY, DayOfWeek.SUNDAY), holidays));

    StringBuilder calendarRows = new StringBuilder(header(version));
    for (CalendarCase calendar : calendars) {
      calendarRows.append("STRATA_CALENDAR(").append(calendar.name).append(", ")
          .append(calendar.cppWeekend);
      for (LocalDate holiday : calendar.holidays) {
        calendarRows.append(", ").append(packed(holiday));
      }
      calendarRows.append(")\n");
    }
    write(output, "calendars.inc", calendarRows);

    StringBuilder dcf = new StringBuilder(header(version));
    for (Mapping mapping : DAY_COUNTS) {
      DayCount oracle = DayCount.of(mapping.strata);
      dcf.append("// ").append(mapping.cpp).append(" -> ").append(mapping.strata).append('\n');
      for (Pair pair : periods()) {
        LocalDate upper = pair.start.isAfter(pair.end) ? pair.start : pair.end;
        double expected = oracle.relativeYearFraction(pair.start, pair.end, schedule(upper));
        dcf.append("STRATA_DCF(").append(mapping.cpp).append(", SatSun, ")
            .append(packed(pair.start)).append(", ").append(packed(pair.end)).append(", ")
            .append(Double.toString(expected)).append(")\n");
      }
    }
    // Bus/252 uses Strata's actual DayCount implementation and built-in calendars.
    for (CalendarCase calendar : calendars.subList(0, 3)) {
      DayCount oracle = DayCount.ofBus252(calendar.calendar.getId());
      for (Pair pair : periods()) {
        double expected = oracle.relativeYearFraction(pair.start, pair.end);
        dcf.append("STRATA_DCF(BUS_252, ").append(calendar.name).append(", ")
            .append(packed(pair.start)).append(", ").append(packed(pair.end)).append(", ")
            .append(Double.toString(expected)).append(")\n");
      }
    }
    write(output, "day_counts.inc", dcf);

    StringBuilder bdc = new StringBuilder(header(version));
    for (Mapping mapping : BUSINESS_DAYS) {
      BusinessDayConvention oracle = BusinessDayConvention.of(mapping.strata);
      bdc.append("// ").append(mapping.cpp).append(" -> ").append(mapping.strata).append('\n');
      for (CalendarCase calendar : calendars) {
        for (LocalDate input = LocalDate.of(2023, 12, 20);
             input.isBefore(LocalDate.of(2025, 1, 6)); input = input.plusDays(1)) {
          LocalDate expected = oracle.adjust(input, calendar.calendar);
          bdc.append("STRATA_BDC(").append(mapping.cpp).append(", ").append(calendar.name)
              .append(", ").append(packed(input)).append(", ").append(packed(expected))
              .append(")\n");
        }
      }
    }
    write(output, "business_days.inc", bdc);
    System.out.println("Generated Strata " + version + " reference fixtures (" + periods().size()
        + " periods, 22 DCF mappings, 6 BDC mappings, 4 explicit calendars)");
  }
}
