#include "date/date_adjustment.h"

#include "date/datetime_helper.h"
#include "date/month_day_year.h"
#include "util/exception.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
datetime date_adjustment::advance(const datetime& d, const tenor& t, bool end_of_month) const
{
    if (t.n() == 0)
    {
        return adjust(d);
    }
    if (t.unit() == tenor_unit::DAY)
    {
        datetime d1 = d;

        d1 += t.n();
        return d1;
    }

    if (t.unit() == tenor_unit::BUSINESS_DAY)
    {
        QUARISMA_CHECK(holidays_ != nullptr, "Clendar is not provided!");

        return holidays_->add_business_days(d, t.n());
    }

    datetime d1 = datetime_helper::add_tenor(d, t);
    if (t.unit() == tenor_unit::WEEK)
    {
        return adjust(d1);
    }

    // we are sure the unit is Months or Years
    if (end_of_month)
    {
        auto mdy  = month_day_year(d);
        auto mdy1 = month_day_year(d1);

        if (mdy.is_end_of_month())
        {
            mdy1 = mdy1.end_of_month();

            return adjust(mdy1.to_datetime());
        }
    }

    return adjust(d1);
}

//-----------------------------------------------------------------------------
date_adjustment_sequence::date_adjustment_sequence(
    std::vector<ptr_const<date_adjustment>>&& adjustments)
    : adjustments_(std::move(adjustments))
{
    QUARISMA_CHECK(!adjustments_.empty(), "DateAdjustmentArray cannot be NULL");
}

//-----------------------------------------------------------------------------
datetime date_adjustment_sequence::adjust(const datetime& base_date) const
{
    datetime date(base_date);
    for (const auto& adjustment : adjustments_)
    {
        date = adjustment->adjust(date);
    }

    return date;
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(date_adjustment_sequence);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(date_adjustment_sequence);

//-----------------------------------------------------------------------------
date_adjustment_from_convention::date_adjustment_from_convention(
    business_day_convention_type convention, const ptr_const<calendar>& holidays)
    : date_adjustment(holidays), convention_(convention)
{
    validate();
}

//-----------------------------------------------------------------------------
datetime date_adjustment_from_convention::adjust(const datetime& d) const
{
    switch (convention_)
    {
    case quarisma::business_day_convention_type::FOLLOWING:
        return holidays_->next_business_day(d);

    case quarisma::business_day_convention_type::MODIFIED_FOLLOWING:
    {
        auto tmp = holidays_->next_business_day(d);
        if (month_day_year(tmp).month != month_day_year(d).month)
        {
            tmp = holidays_->previous_business_day(d);
        }
        return tmp;
    }

    case quarisma::business_day_convention_type::PRECEDING:
        return holidays_->previous_business_day(d);

    case quarisma::business_day_convention_type::MODIFIED_PRECEDING:
    {
        auto tmp = holidays_->previous_business_day(d);
        if (month_day_year(tmp).month != month_day_year(d).month)
        {
            tmp = holidays_->next_business_day(d);
        }
        return tmp;
    }

    case quarisma::business_day_convention_type::UNADJUSTED:
        return d;

    case quarisma::business_day_convention_type::IMM:
        return datetime_helper::next_imm_date(d);

    case quarisma::business_day_convention_type::CAD_IMM:
        return holidays_->previous_business_day(datetime_helper::next_imm_date(d));

    case quarisma::business_day_convention_type::AUD_IMM:
        return holidays_->previous_business_day(
            datetime_helper::next_imm_date(d, 3, quarisma::week_day_type::FRIDAY, 2));

    case quarisma::business_day_convention_type::NZD_IMM:
        return datetime_helper::next_imm_date(d, 3, quarisma::week_day_type::WEDNESDAY, 9, false);

    case quarisma::business_day_convention_type::CDS_IMM:
        return datetime_helper::credit_imm_date(d);

    case quarisma::business_day_convention_type::FX_FORWARD:
    {
        auto tmp = holidays_->next_business_day(d);
        if (month_day_year(tmp).month != month_day_year(d).month)
        {
            tmp = holidays_->previous_business_day(tmp);
        }
        return tmp;
    }

    case quarisma::business_day_convention_type::LAST_DAY:
    {
        month_day_year mdy(d);
        return mdy.end_of_month().to_datetime();
    }

    case quarisma::business_day_convention_type::FIRST_DAY:
    {
        month_day_year mdy(d);
        return mdy.first_day_of_month().to_datetime();
    }

    case quarisma::business_day_convention_type::KOREAN:
    {
        auto tmp = holidays_->next_business_day(d);

        if (tmp.week_day() == quarisma::week_day_type::SATURDAY)
        {
            tmp = holidays_->previous_business_day(tmp);
        }
        return tmp;
    }

    case quarisma::business_day_convention_type::ISRAELI:
    {
        auto tmp = d;
        if (holidays_->is_business_day(tmp))
        {
            tmp = holidays_->next_business_day(tmp);
        }
        else
        {
            tmp = holidays_->previous_business_day(tmp);
        }
        return tmp;
    }

    case quarisma::business_day_convention_type::LAST_BDAY:
    {
        month_day_year mdy(d);
        return holidays_->previous_business_day(mdy.end_of_month().to_datetime());
    }

    case quarisma::business_day_convention_type::FIRST_BDAY:
    {
        month_day_year mdy(d);
        return holidays_->next_business_day(mdy.first_day_of_month().to_datetime());
    }

    case quarisma::business_day_convention_type::CDS_IMM_ADJ:
    {
        auto tmp = datetime_helper::credit_imm_date(d);
        return holidays_->next_business_day(tmp);
    }

    case quarisma::business_day_convention_type::NEXT_THURSDAY:
    {
        return d.next_or_same(quarisma::week_day_type::THURSDAY);
    }

    default:
        QUARISMA_THROW("unknown business-day convention");
    }
}

//-----------------------------------------------------------------------------

void date_adjustment_from_convention::validate() const
{
    switch (convention_)
    {
    case quarisma::business_day_convention_type::FOLLOWING:
    case quarisma::business_day_convention_type::MODIFIED_FOLLOWING:
    case quarisma::business_day_convention_type::PRECEDING:
    case quarisma::business_day_convention_type::MODIFIED_PRECEDING:
    case quarisma::business_day_convention_type::CAD_IMM:
    case quarisma::business_day_convention_type::AUD_IMM:
    case quarisma::business_day_convention_type::FX_FORWARD:
    case quarisma::business_day_convention_type::KOREAN:
    case quarisma::business_day_convention_type::ISRAELI:
    case quarisma::business_day_convention_type::LAST_BDAY:
    case quarisma::business_day_convention_type::FIRST_BDAY:
    case quarisma::business_day_convention_type::CDS_IMM_ADJ:
        QUARISMA_CHECK_VALUE(
            holidays_ != nullptr,
            "holidays_ cannot be nullptr for the selected business day convention.");
        break;

    case quarisma::business_day_convention_type::UNADJUSTED:
    case quarisma::business_day_convention_type::IMM:
    case quarisma::business_day_convention_type::NZD_IMM:
    case quarisma::business_day_convention_type::CDS_IMM:
    case quarisma::business_day_convention_type::LAST_DAY:
    case quarisma::business_day_convention_type::FIRST_DAY:
    case quarisma::business_day_convention_type::NEXT_THURSDAY:
        break;

    default:
        throw std::invalid_argument("Unknown business day convention.");
    }
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(date_adjustment_from_convention);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(date_adjustment_from_convention);

//-----------------------------------------------------------------------------
date_adjustment_roll_day::date_adjustment_roll_day(int roll_day, bool ignore_leap_years)
    : roll_day_(roll_day), ignore_leap_years_(ignore_leap_years)
{
    validate();
}

//-----------------------------------------------------------------------------
datetime date_adjustment_roll_day::adjust(const datetime& base_date) const
{
    month_day_year mdy(base_date);
    mdy.day = std::min(roll_day_, mdy.month_length(ignore_leap_years_));
    return mdy.to_datetime();
}

//-----------------------------------------------------------------------------
void date_adjustment_roll_day::validate() const
{
    QUARISMA_CHECK(
        (roll_day_ >= 1 && roll_day_ <= 31), "The day of the month must be between 1 and 31");
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(date_adjustment_roll_day);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(date_adjustment_roll_day);

//-----------------------------------------------------------------------------
date_adjustment_weekday::date_adjustment_weekday(quarisma::week_day_type weekday) : weekday_(weekday)
{
}

//-----------------------------------------------------------------------------
date_adjustment_roll_nth_weekday::date_adjustment_roll_nth_weekday(
    int n, quarisma::week_day_type weekday)
    : date_adjustment_weekday(weekday), n_(n)
{
    validate();
}

//-----------------------------------------------------------------------------
datetime date_adjustment_roll_nth_weekday::adjust(const datetime& base_date) const
{
    return month_day_year(base_date).nth_week_day_of_month(n_, weekday_).to_datetime();
}

//-----------------------------------------------------------------------------
void date_adjustment_roll_nth_weekday::validate() const
{
    QUARISMA_CHECK(
        (n_ >= -4 && n_ <= 4), "The ordinal number for the nth weekday must be between -4 and 4");
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(date_adjustment_roll_nth_weekday);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(date_adjustment_roll_nth_weekday);

//-----------------------------------------------------------------------------
date_adjustment_roll_last_week_day::date_adjustment_roll_last_week_day(
    quarisma::week_day_type weekday)
    : date_adjustment_weekday(weekday)
{
}

//-----------------------------------------------------------------------------
datetime date_adjustment_roll_last_week_day::adjust(const datetime& base_date) const
{
    return month_day_year(base_date).last_week_day_of_month(weekday_).to_datetime();
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(date_adjustment_roll_last_week_day);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(date_adjustment_roll_last_week_day);

//-----------------------------------------------------------------------------
date_adjustment_roll_before_week_day::date_adjustment_roll_before_week_day(
    int month_day, quarisma::week_day_type weekday)
    : date_adjustment_weekday(weekday), month_day_(month_day)
{
}

//-----------------------------------------------------------------------------
datetime date_adjustment_roll_before_week_day::adjust(const datetime& base_date) const
{
    return month_day_year(base_date).on_or_before_weekday(month_day_, weekday_).to_datetime();
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(date_adjustment_roll_before_week_day);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(date_adjustment_roll_before_week_day);

//-----------------------------------------------------------------------------
date_adjustment_roll_after_week_day::date_adjustment_roll_after_week_day(
    int month_day, quarisma::week_day_type weekday)
    : date_adjustment_weekday(weekday), month_day_(month_day)
{
}

//-----------------------------------------------------------------------------
datetime date_adjustment_roll_after_week_day::adjust(const datetime& base_date) const
{
    return month_day_year(base_date).on_or_after_weekday(month_day_, weekday_).to_datetime();
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(date_adjustment_roll_after_week_day);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(date_adjustment_roll_after_week_day);

//-----------------------------------------------------------------------------
date_adjustment_roll_same_week_day::date_adjustment_roll_same_week_day(
    quarisma::week_day_type weekday)
    : date_adjustment_weekday(weekday)
{
}

//-----------------------------------------------------------------------------
datetime date_adjustment_roll_same_week_day::adjust(const datetime& base_date) const
{
    int weekday_index = (int)base_date.week_day() - (int)weekday_;

    return datetime(base_date.as_float() - weekday_index);
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(date_adjustment_roll_same_week_day);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(date_adjustment_roll_same_week_day);

}  // namespace quarisma
