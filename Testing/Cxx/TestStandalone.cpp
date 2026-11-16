#include <cmath>
#include <type_traits>

#include <gtest/gtest.h>

#include "common/interpolator_double_factory.h"
#include "calendar.h"
#include "month_day_year.h"
#include "tenor.h"
#include "matrix_operation/linear_solver.h"
#include "model/events.h"
#include "model/sabr_analytics.h"
#include "model/sigma_volatility_inspired.h"
#include "model/zabr/zabr_classical_analytics.h"
#include "optimization_algorithm/levenberg_marquardt.h"
#include "term_structure/surface_term_structure.h"

using namespace datetime;

TEST(Standalone, DateAndUtilNamesUseTheSameTypes)
{
    static_assert(std::is_same_v<year_month_day, month_day_year>);
    static_assert(std::is_same_v<week_day_type, week_day_enum>);
    EXPECT_EQ(tenor(frequency_type::QUARTERLY), tenor(frequency_enum::QUARTERLY));
    EXPECT_EQ(tenor(frequency_type::MONTHLY).n(), 1);
    EXPECT_EQ(tenor(frequency_enum::MONTHLY).n(), 1);
    EXPECT_EQ(tenor(frequency_type::BIWEEKLY).to_string(), "2w");
}

TEST(Standalone, MatrixRowsAreWritableViewsAndCopiesOwnTheirData)
{
    matrix<double> values(2, 3);
    values = 1.0;
    auto row = values[1];
    row[2] = 4.0;
    EXPECT_DOUBLE_EQ(values[1][2], 4.0);
    row = vector<double>{5.0, 6.0, 7.0};
    EXPECT_DOUBLE_EQ(values[1][0], 5.0);
    auto copied = values;
    copied[1][0] = 99.0;
    EXPECT_DOUBLE_EQ(values[1][0], 5.0);
    EXPECT_DOUBLE_EQ((transpose(values) * values)[0][2], 36.0);
}

TEST(Standalone, DateParsingValidatesInEveryBuildConfiguration)
{
    EXPECT_EQ(year_month_day("Jan2026").year, 2026);
    EXPECT_EQ(year_month_day("Jan2026").month, 1);
    EXPECT_THROW(year_month_day("2026-02-30"), exception);
    EXPECT_THROW(year_month_day("2026-00-01"), exception);
    EXPECT_THROW(year_month_day("202X-01-01"), exception);
}

TEST(Standalone, PivotedLinearSolveReusesItsFactorization)
{
    double matrix_values[] = {0.0, 2.0, 1.0, 3.0};
    datetime_int pivots[2]{};
    double first[] = {4.0, 7.0};
    linear_solver(matrix_values, pivots, 2, first);
    EXPECT_NEAR(first[0], 1.0, 1e-14);
    EXPECT_NEAR(first[1], 2.0, 1e-14);
    double second[] = {2.0, 4.0};
    linear_solver(matrix_values, pivots, 2, second, linear_solver_type::LU_UPFRONT_LINEAR_SOLVER);
    EXPECT_NEAR(second[0], 1.0, 1e-14);
    EXPECT_NEAR(second[1], 1.0, 1e-14);
}

TEST(Standalone, NamedCalendarsRequireExplicitHolidayData)
{
    auto holiday = year_month_day(2026, 12, 25).to_datetime();
    calendar source(weekend_type_enum::SATURDAY_SUNDAY, {holiday});
    calendar::register_calendar("standalone-test", source);
    calendar restored("standalone-test");
    EXPECT_FALSE(restored.is_business_day(holiday));
    EXPECT_EQ(restored.next_business_day(holiday), year_month_day(2026, 12, 28).to_datetime());
    EXPECT_THROW(calendar("unregistered-test-calendar"), exception);
}

TEST(Standalone, MatrixSerializationRetainsDimensionsAndValues)
{
    matrix<double> values(2, 3);
    values = 0.01;
    values[1][2] = 0.05;
    auto surface = util::make_ptr_const<surface_term_structure>(
        std::vector<::datetime::datetime>{::datetime::datetime(40000), ::datetime::datetime(40100)},
        std::vector<::datetime::datetime>{::datetime::datetime(40000), ::datetime::datetime(40100), ::datetime::datetime(40200)}, values);
    auto bytes = serialization::access::binary_serialize(surface);
    auto restored = serialization::access::binary_deserialize<surface_term_structure>(bytes);
    EXPECT_DOUBLE_EQ(restored->at(::datetime::datetime(40100), ::datetime::datetime(40200)), 0.05);
    EXPECT_DOUBLE_EQ(restored->at(::datetime::datetime(40000), ::datetime::datetime(40000)), 0.01);
}

TEST(Standalone, CompositeInterpolationKeepsSwitchPoints)
{
    auto curve = interpolator_double_factory::create_composite_interpolator(
        {::datetime::datetime(40000), ::datetime::datetime(40100), ::datetime::datetime(40200)}, {1.0, 2.0, 4.0},
        {::datetime::datetime(40100)}, {interpolation_enum::LINEAR, interpolation_enum::LINEAR});
    EXPECT_DOUBLE_EQ(curve->interpolate(::datetime::datetime(40050)), 1.5);
    EXPECT_DOUBLE_EQ(curve->interpolate(::datetime::datetime(40150)), 3.0);
}

TEST(Standalone, LevenbergMarquardtFitsAFullRankSystem)
{
    vector<double> parameters{0.0, 0.0};
    levenberg_marquardt solver(2, 3, [](const vector<double>& x, vector<double>& y)
    {
        y[0] = x[0] + x[1] - 3.0;
        y[1] = 2.0 * x[0] - x[1];
        y[2] = x[0] - 1.0;
    });
    solver_options_lm options(100);
    options.set_use_geodesic(false);
    options.set_function_tolerance(1e-10);
    solver.solve(parameters, options);
    EXPECT_NEAR(parameters[0], 1.0, 1e-8);
    EXPECT_NEAR(parameters[1], 2.0, 1e-8);
}

TEST(Standalone, SabrAndZabrAnalyticsUseStandaloneNumericalSupport)
{
    EXPECT_NEAR(sabr_analytics::normal_volatility(0.04, 0.04, 1.0, 0.01, 0.0, 0.0, 0.0),
                0.01, 1e-14);
    zabr_classical_analytics model(1.0, 0.04, 0.5, -0.03, 0.02, 0.3, -0.2, 1.0);
    EXPECT_NEAR(model.sigma(0.04), 0.02 * std::sqrt(0.07), 1e-15);
    vector<double> derivatives(model.state_parameters_size());
    derivatives = 0.0;
    model.sigma_aad(1.0, 0.04, derivatives.data());
    EXPECT_NEAR(derivatives[model.alpha_aad_offset()], std::sqrt(0.07), 1e-14);
}

TEST(Standalone, EventsKeepDatesAndWeightsAlignedWhenSorted)
{
    events value({::datetime::datetime(40200), ::datetime::datetime(40000), ::datetime::datetime(40100)}, {3.0, 1.0, 2.0});
    value.sort_by_date();
    ASSERT_EQ(value.size(), 3);
    EXPECT_EQ(value.get_event(0), std::make_pair(::datetime::datetime(40000), 1.0));
    EXPECT_EQ(value.get_event(2), std::make_pair(::datetime::datetime(40200), 3.0));
}
