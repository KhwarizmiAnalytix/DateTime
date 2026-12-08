// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

package datetime.reference;

import com.opengamma.strata.basics.ReferenceData;
import com.opengamma.strata.basics.currency.Currency;
import com.opengamma.strata.basics.currency.CurrencyPair;
import com.opengamma.strata.basics.date.BusinessDayAdjustment;
import com.opengamma.strata.basics.date.BusinessDayConventions;
import com.opengamma.strata.basics.date.DaysAdjustment;
import com.opengamma.strata.basics.date.HolidayCalendarId;
import com.opengamma.strata.basics.date.ImmutableHolidayCalendar;
import com.opengamma.strata.basics.index.IborIndices;
import com.opengamma.strata.basics.index.ImmutableFxIndex;
import com.opengamma.strata.basics.schedule.Frequency;
import com.opengamma.strata.basics.schedule.PeriodicSchedule;
import com.opengamma.strata.basics.schedule.RollConventions;
import com.opengamma.strata.basics.schedule.StubConvention;
import com.opengamma.strata.basics.value.ValueSchedule;
import com.opengamma.strata.product.common.PayReceive;
import com.opengamma.strata.product.rate.IborRateComputation;
import com.opengamma.strata.product.swap.FxResetCalculation;
import com.opengamma.strata.product.swap.FxResetFixingRelativeTo;
import com.opengamma.strata.product.swap.FxResetNotionalExchange;
import com.opengamma.strata.product.swap.IborRateCalculation;
import com.opengamma.strata.product.swap.NotionalExchange;
import com.opengamma.strata.product.swap.NotionalSchedule;
import com.opengamma.strata.product.swap.PaymentRelativeTo;
import com.opengamma.strata.product.swap.PaymentSchedule;
import com.opengamma.strata.product.swap.RateCalculationSwapLeg;
import com.opengamma.strata.product.swap.RatePaymentPeriod;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.DayOfWeek;
import java.time.LocalDate;
import java.util.ArrayList;
import java.util.List;

/** Expected MTM schedules come from resolved Strata product objects, never DateTime. */
public final class FxScheduleReference {
  private static final HolidayCalendarId ACCRUAL = HolidayCalendarId.of("DateTimeAccrual");
  private static final HolidayCalendarId PAYMENT = HolidayCalendarId.of("DateTimePayment");
  private static final HolidayCalendarId FX = HolidayCalendarId.of("DateTimeFx");

  private record Case(String name, String start, String end, String accrual, String payment,
                      String stub, boolean endFixing, int fixingDays, boolean businessDays,
                      boolean knownInitial, int flags, boolean payAtStart, boolean fx) {}

  private static int packed(LocalDate date) {
    return date.getYear() * 10000 + date.getMonthValue() * 100 + date.getDayOfMonth();
  }

  public static void write(Path output, String version) throws IOException {
    if (!version.equals(FxResetCalculation.class.getPackage().getImplementationVersion())) {
      throw new IllegalStateException("Strata product runtime does not match " + version);
    }
    var data = ReferenceData.of(java.util.Map.of(
        ACCRUAL, ImmutableHolidayCalendar.of(ACCRUAL, List.of(LocalDate.of(2024, 4, 1)),
            DayOfWeek.SATURDAY, DayOfWeek.SUNDAY),
        PAYMENT, ImmutableHolidayCalendar.of(PAYMENT, List.of(LocalDate.of(2024, 5, 2),
            LocalDate.of(2024, 7, 2)), DayOfWeek.SATURDAY, DayOfWeek.SUNDAY),
        FX, ImmutableHolidayCalendar.of(FX, List.of(LocalDate.of(2024, 1, 29),
            LocalDate.of(2024, 4, 29)), DayOfWeek.FRIDAY, DayOfWeek.SATURDAY)))
        .combinedWith(ReferenceData.standard());
    var index = ImmutableFxIndex.builder().name("DateTime-EUR-USD")
        .currencyPair(CurrencyPair.of(Currency.EUR, Currency.USD)).fixingCalendar(FX)
        .maturityDateOffset(DaysAdjustment.ofBusinessDays(2, FX)).build();
    var fxAdjustment = BusinessDayAdjustment.of(BusinessDayConventions.FOLLOWING, FX);
    List<Case> cases = new ArrayList<>();
    // Every nonempty combination of initial, intermediate and final exchanges,
    // with and without a known first notional, at period start and period end.
    for (int flags = 1; flags <= 7; flags++) {
      for (boolean known : new boolean[]{false, true}) {
        for (boolean atEnd : new boolean[]{false, true}) {
          cases.add(new Case("Flags" + flags + (known ? "Known" : "Observed")
              + (atEnd ? "End" : "Start"), "2024-01-31", "2025-01-31", "3M", "3M",
              "NONE", atEnd, -2, true, known, flags, false, true));
        }
      }
    }
    cases.add(new Case("Grouped", "2024-01-31", "2025-01-31", "1M", "3M",
        "NONE", false, -2, true, false, 7, false, true));
    cases.add(new Case("GroupedEnd", "2024-01-31", "2025-01-31", "3M", "6M",
        "NONE", true, -2, true, true, 7, false, true));
    cases.add(new Case("Term", "2024-01-31", "2024-12-10", "3M", "T",
        "SHORT_FINAL", false, -2, true, false, 7, false, true));
    cases.add(new Case("KnownTerm", "2024-01-31", "2024-12-10", "3M", "T",
        "SHORT_FINAL", true, -2, true, true, 7, false, true));
    for (String stub : List.of("SHORT_INITIAL", "LONG_INITIAL", "SHORT_FINAL", "LONG_FINAL")) {
      boolean initial = stub.endsWith("INITIAL");
      cases.add(new Case(stub, initial ? "2024-01-10" : "2024-01-31",
          initial ? "2024-12-31" : "2024-12-10", "3M", "3M", stub,
          false, -2, true, false, 7, false, true));
    }
    for (int days : new int[]{0, 2}) {
      for (boolean business : new boolean[]{false, true}) {
        cases.add(new Case("Offset" + days + (business ? "Business" : "Calendar"),
            "2024-01-31", "2025-01-31", "3M", "3M", "NONE",
            false, days, business, false, 7, false, true));
      }
    }
    cases.add(new Case("NegativeCalendar", "2024-01-31", "2025-01-31", "3M", "3M",
        "NONE", true, -2, false, false, 7, false, true));
    cases.add(new Case("PayAtStart", "2024-01-31", "2025-01-31", "3M", "3M",
        "NONE", false, -2, true, false, 7, true, true));
    cases.add(new Case("ConstantNotional", "2024-01-31", "2025-01-31", "3M", "3M",
        "NONE", false, -2, true, false, 7, false, false));

    StringBuilder rows = new StringBuilder("// Generated by Scripts/strata_reference.py; do not edit.\n"
        + "// Oracle: com.opengamma.strata:strata-product:" + version + ".\n"
        + "// Source: https://github.com/OpenGamma/Strata/tree/v" + version + "\n");
    for (Case input : cases) {
      var accrual = PeriodicSchedule.builder().startDate(LocalDate.parse(input.start))
          .endDate(LocalDate.parse(input.end)).frequency(Frequency.parse("P" + input.accrual))
          .rollConvention(RollConventions.EOM).stubConvention(StubConvention.valueOf(input.stub))
          .businessDayAdjustment(BusinessDayAdjustment.of(BusinessDayConventions.FOLLOWING, ACCRUAL))
          .build();
      var offset = input.businessDays ? DaysAdjustment.ofBusinessDays(input.fixingDays, FX, fxAdjustment)
          : DaysAdjustment.ofCalendarDays(input.fixingDays, fxAdjustment);
      var fx = FxResetCalculation.builder().index(index).referenceCurrency(Currency.EUR)
          .fixingRelativeTo(input.endFixing ? FxResetFixingRelativeTo.PERIOD_END
              : FxResetFixingRelativeTo.PERIOD_START).fixingDateOffset(offset);
      if (input.knownInitial) fx.initialNotionalValue(1_200_000d);
      var notional = NotionalSchedule.builder().currency(Currency.USD)
          .amount(ValueSchedule.of(1_000_000d)).initialExchange((input.flags & 1) != 0)
          .intermediateExchange((input.flags & 2) != 0).finalExchange((input.flags & 4) != 0);
      if (input.fx) notional.fxReset(fx.build());
      var resolved = RateCalculationSwapLeg.builder().payReceive(PayReceive.RECEIVE)
          .accrualSchedule(accrual).paymentSchedule(PaymentSchedule.builder()
              .paymentFrequency(input.payment.equals("T") ? Frequency.TERM
                  : Frequency.parse("P" + input.payment))
              .paymentRelativeTo(input.payAtStart ? PaymentRelativeTo.PERIOD_START : PaymentRelativeTo.PERIOD_END)
              .paymentDateOffset(DaysAdjustment.ofBusinessDays(2, PAYMENT)).build())
          .notionalSchedule(notional.build()).calculation(IborRateCalculation.builder()
              .index(IborIndices.USD_LIBOR_3M).fixingDateOffset(DaysAdjustment.ofBusinessDays(-1, ACCRUAL))
              .build()).build().resolve(data);
      rows.append("STRATA_FX_INPUT(").append(input.name).append(", ").append(packed(LocalDate.parse(input.start)))
          .append(", ").append(packed(LocalDate.parse(input.end))).append(", \"").append(input.accrual)
          .append("\", \"").append(input.payment).append("\", ").append(input.stub).append(", ")
          .append(input.endFixing).append(", ").append(input.fixingDays).append(", ")
          .append(input.businessDays).append(", ").append(input.knownInitial).append(", ")
          .append(input.flags).append(", ").append(input.payAtStart).append(", ").append(input.fx).append(")\n");
      List<RatePaymentPeriod> payments = resolved.getPaymentPeriods().stream()
          .map(p -> (RatePaymentPeriod) p).toList();
      int accrualIndex = 0;
      for (int i = 0; i < payments.size(); i++) {
        var payment = payments.get(i);
        int first = accrualIndex;
        for (var period : payment.getAccrualPeriods()) {
          var fixing = ((IborRateComputation) period.getRateComputation()).getFixingDate();
          rows.append("STRATA_FX_ACCRUAL(").append(input.name).append(", ").append(accrualIndex++)
              .append(", ").append(packed(period.getStartDate())).append(", ")
              .append(packed(period.getEndDate())).append(", ").append(packed(fixing)).append(")\n");
        }
        var observation = payment.getFxResetObservation();
        rows.append("STRATA_FX_PAYMENT(").append(input.name).append(", ").append(i).append(", ")
            .append(first).append(", ").append(payment.getAccrualPeriods().size()).append(", ")
            .append(packed(payment.getPaymentDate())).append(", ")
            .append(observation.isPresent() ? packed(input.endFixing ? payment.getEndDate() : payment.getStartDate()) : 0)
            .append(", ").append(observation.isPresent() ? packed(observation.get().getFixingDate()) : 0).append(")\n");
      }
      int eventIndex = 0;
      for (var event : resolved.getPaymentEvents()) {
        int paymentIndex = -1;
        double amount;
        int fixing = 0;
        if (event instanceof FxResetNotionalExchange exchange) {
          amount = exchange.getNotionalAmount().getAmount();
          fixing = packed(exchange.getObservation().getFixingDate());
          for (int i = 0; i < payments.size(); i++) {
            if (payments.get(i).getFxResetObservation().equals(java.util.Optional.of(exchange.getObservation()))) {
              if (paymentIndex != -1) throw new IllegalStateException("Ambiguous observation in fixture");
              paymentIndex = i;
            }
          }
        } else {
          amount = ((NotionalExchange) event).getPaymentAmount().getAmount();
          paymentIndex = input.fx ? 0 : amount < 0 ? 0 : payments.size() - 1;
        }
        if (paymentIndex < 0) throw new IllegalStateException("Unmatched exchange in fixture");
        String type = amount < 0 ? (paymentIndex == 0 ? "INITIAL" : "INTERMEDIATE_RESET")
            : (paymentIndex == payments.size() - 1 ? "FINAL" : "INTERMEDIATE_RETURN");
        rows.append("STRATA_FX_EXCHANGE(").append(input.name).append(", ").append(eventIndex++)
            .append(", ").append(paymentIndex).append(", ").append(type).append(", ")
            .append(packed(event.getPaymentDate())).append(", ").append(fixing).append(")\n");
      }
    }
    Files.writeString(output.resolve("fx_schedules.inc"), rows, StandardCharsets.UTF_8);
    System.out.println("Generated " + cases.size() + " resolved Strata FX schedule scenarios");
  }
}
