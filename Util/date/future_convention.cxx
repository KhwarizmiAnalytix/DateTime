#include "date/future_convention.h"

#include <algorithm>  // for std::swap
#include <memory>     // for std::shared_ptr or std::unique_ptr
#include <set>
#include <vector>

#include "date/calendar.h"
#include "date/date_adjustment.h"
#include "date/datetime.h"
#include "date/datetime_helper.h"
#include "date/day_count_convention.h"
#include "date/month_day_year.h"
#include "date/tenor.h"
#include "util/exception.h"
#include "util/logger.h"

namespace quarisma
{

future_convention::future_convention(
    business_day_convention_type /*roll_conv*/, datetime /*ref_info_date*/) {};

datetime future_convention::expiry(
    QUARISMA_UNUSED datetime         ref_date,
    QUARISMA_UNUSED int              period_months,
    QUARISMA_UNUSED future_date_type date_type) const
{
    //if (isIMM20CDS(false))
    //{
    //    return FutConv::nextExpiry_CDS(ref_date, period_months, isIMM20CDS(true));
    //}

    //const YM ym     = calcExpiryMonthYear(ref_date, period_months, date_type);
    //datetime     expiry = expiryForYM(ym);

    //// If expiry is less than the refDate when period_months is positive, we bump forward month and year
    //bool adjFwd = period_months > 0 && expiry < ref_date;
    //if (adjFwd)
    //{
    //    const int increMonth = ym.m + period_months;
    //    expiry               = expiryForYM(
    //        {ym.y + (int)floor(double((increMonth - 1) / 12)),
    //         increMonth % 12 == 0 ? 12 : increMonth % 12});
    //}

    //int i = 1;
    //// We assume that, if ever defined, there should be a contract in the next 12 months
    //while (i < 12 && expiry.empty())
    //{
    //    expiry = expiryForYM({ym.y, ym.m + i});
    //    ++i;
    //}

    //return expiry;
    return datetime();
}

datetime future_convention::expiry(
    datetime ref_date, const std::string& period_label, future_date_type date_type) const
{
    datetime tmp(ref_date);
    size_t   label_len = period_label.size();

    if (label_len >= 3 &&
        (period_label.find("IMM") == 0 || period_label.find("FUT") == 0))  //NOLINT
    {
        const int period = period_label.find("FUT") == 0 ? 1 : 3;  //NOLINT

        // Find the first digit position in the string starting from index 3
        auto digit_pos_it   = std::find_if(period_label.begin() + 3, period_label.end(), ::isdigit);
        const int digit_pos = (digit_pos_it == period_label.end())
                                  ? -1
                                  : (int)std::distance(period_label.begin(), digit_pos_it);

        const int num_futs = (digit_pos == -1) ? 1 : std::stoi(period_label.substr(digit_pos));

        for (int i = 0; i < num_futs; ++i)
        {
            // If ref_date == expiry of current contract,
            // then current contract is expired as of ref date and following contract is desired.
            // But if date_type == future_date_type::FDT_LAST_TRADING and ref_date == last trading date,
            // current contract is still trading through ref_date and is considered "next".
            if (i || date_type == future_date_type::FDT_EXPIRY)
                ++tmp;
            tmp = expiry(tmp, period, date_type);
        }
        return tmp;
    }
    else if (label_len >= 3 && period_label.find("SER") == 0)  //NOLINT
    {
        const int num_futs = (label_len == 3) ? 1 : std::stoi(period_label.substr(3));
        for (int i = 0; i < num_futs; ++i)
        {
            tmp = expiry(++tmp, 1);
            if (tmp == expiry(tmp, 3))
                tmp = expiry(++tmp, 1);
        }
        return tmp;
    }
    else if (period_label.back() == 'i' && period_label.find('x') != std::string::npos)  //NOLINT
    {
        // e.g. "3x6i"
        std::vector<std::string> exp_tenor;
        size_t                   x_pos = period_label.find('x');  //NOLINT
        if (x_pos != std::string::npos)
        {
            exp_tenor.push_back(period_label.substr(0, x_pos));
            exp_tenor.push_back(period_label.substr(x_pos + 1));
        }

        if (exp_tenor.size() == 2)
        {
            month_day_year exp_dt(ref_date);
            exp_dt.month += std::stoi(exp_tenor[0]);
            exp_dt.day = 1;

            return expiry(exp_dt.to_datetime(), 1, future_date_type::FDT_EXPIRY);
        }
    }
    return datetime();
}

/*static*/ std::string future_convention::holiday_code(future_convention_type conv)
{
    switch (conv)
    {
    case future_convention_type::FFUND:
    case future_convention_type::SOFRQ:
        return "NSE";
    case future_convention_type::SONIA:
    case future_convention_type::SONIA3M:
        return "LDN";
    case future_convention_type::ESTR3M:
        return "EUR";
    case future_convention_type::TONA3M:
        return "TOK";
    case future_convention_type::IB30D:
        return "ASX";
    case future_convention_type::EONIA:
    case future_convention_type::BUND:
        return "EUR";
    case future_convention_type::GILT:
        return "LDN";
    case future_convention_type::JGB:
    case future_convention_type::JGBMini:
        return "TOK";
    case future_convention_type::UST:
    case future_convention_type::USTShort:
    case future_convention_type::UST_OPT:
    case future_convention_type::UST_OPT_1W:
    case future_convention_type::UST_OPT_2W:
    case future_convention_type::UST_OPT_3W:
    case future_convention_type::UST_OPT_4W:
    case future_convention_type::UST_OPT_5W:
    case future_convention_type::UST_OPT_1WE:
    case future_convention_type::UST_OPT_2WE:
    case future_convention_type::UST_OPT_3WE:
    case future_convention_type::UST_OPT_4WE:
    case future_convention_type::UST_OPT_5WE:
    case future_convention_type::UST_OPT_1MO:
    case future_convention_type::UST_OPT_2MO:
    case future_convention_type::UST_OPT_3MO:
    case future_convention_type::UST_OPT_4MO:
    case future_convention_type::UST_OPT_5MO:
    case future_convention_type::IRMC_CME:
        return "NYT";
    case future_convention_type::IMM_CAD:
    case future_convention_type::CGB:
        return "TOR";
    case future_convention_type::IMM_AUD:
    case future_convention_type::IMM_AUD_15:
        return "SYD";
    case future_convention_type::IMM_NZD:
        return "ACK,WEL";
    case future_convention_type::IMM_FMG:
        return "KUL";
    case future_convention_type::KTB:
        return "SEO";
    case future_convention_type::IMM_TGB:
        return "BGK";
    case future_convention_type::IGB:
        return "BOM";
    case future_convention_type::TOTEM:
        return "LDN,NYC";
    case future_convention_type::CGB_CFFEX:
        return "BEJ";
    // Add cases for other enum values as needed
    default:
        QUARISMA_THROW("not linked with calendar!");
    }
}

datetime future_convention::future_date_for_month_year(
    future_date_type date_type, int y, int m) const
{
    //month_day_year::normaliseMonthYear(y, m);
    int         last_trading_lag = -1;
    bool        is_bond_future(false);
    bool        is_cash_settled(false);
    bool        first_deliv_is_first_of_month(false);
    int         first_deliv_lag = 0;
    std::string hols_str;
    datetime    expiry;
    int         which_week = -1;
    switch (convention_type_)
    {
    case future_convention_type::IMM:
        expiry = month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY);
        break;

    case future_convention_type::IMM_20:
        expiry = month_day_year(y, m, 20).to_datetime();
        break;

    // Last trading day is last (NY) business day of delivery month, settlement following day
    // https://www.cmegroup.com/trading/interest-rates/files/IR-143_FEDFUNDS_lo_res_web.pdf
    case future_convention_type::FFUND:  // SOFRM is same as FedFunds
        hols_str = "NSE";
        if (date_type == future_date_type::FDT_FIXING_START_DATE)
            expiry = month_day_year(y, m, 1).to_datetime();
        // 1st of month regardless of business holidays/week-ends. fixing for this 1st date will be the last known one (potentially from month before)
        else
        {
            expiry = calendar(hols_str).add_business_days(
                month_day_year(y, m + 1, 1).to_datetime(),
                -1);  // [Anas]: This should be bumped by -settlelag for the given future, needs refactoring as we don't have access to settlelag
            expiry = calendar(hols_str).add_business_days(
                expiry, 1);  // this should be settle lag instead of +1.
        }
        last_trading_lag = 1;
        break;

    // last trading day is last (LSE) business day of delivery month, settlement following day
    // https://www.theice.com/products/66380299/One-Month-SONIA-Index-Futures
    case future_convention_type::SONIA:
        hols_str = "LDN";
        if (date_type == future_date_type::FDT_FIXING_START_DATE)
            expiry = month_day_year(y, m, 1).to_datetime();
        // same as FedFunds & SOFR 1M above: 1st of month regardless of business holidays/week-ends. fixing for this 1st date will be the last known one (potentially from month before)
        else
        {
            expiry = calendar(hols_str).add_business_days(
                month_day_year(y, m + 1, 1).to_datetime(),
                -1);  // [Anas]: This should be bumped by -settlelag for the given future, needs refactoring as we don't have access to settlelag
            expiry = calendar(hols_str).add_business_days(
                expiry, 1);  // this should be settle lag instead of +1
        }
        last_trading_lag = 1;
        break;

    // Last trading day One business day prior to the third Wednesday of the next quarterly Delivery Month
    // https://www.theice.com/products/68361266/Three-Month-SONIA-Index-Futures/specs
    case future_convention_type::SONIA3M:
        hols_str = std::string("LDN");
        if (date_type == future_date_type::FDT_FIXING_START_DATE)
            expiry = calendar(hols_str).add_business_days(
                month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY),
                0);
        else
        {
            const calendar hol_obj(hols_str);
            expiry = hol_obj.add_business_days(
                month_day_year(y, m + 3, 21)
                    .to_datetime()
                    .previous_or_same(week_day_type::WEDNESDAY),
                -1);
            expiry = hol_obj.add_business_days(expiry, 1);
            // [Anas]: This should be settlelag for the given future, needs refactoring
        }
        last_trading_lag = 1;
        break;

    // One business day prior to the third Wednesday of the next quarterly Delivery Month
    // https://www.cmegroup.com/articles/2022/three-month-estr-futures-final-settlement-calculation.html
    // https://www.cmegroup.com/content/dam/cmegroup/notices/ser/2022/09/SER-9059.pdf
    case future_convention_type::ESTR3M:
        hols_str = std::string("EUR");
        if (date_type == future_date_type::FDT_FIXING_START_DATE)
            expiry = calendar(hols_str).add_business_days(
                month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY),
                0);
        else
        {
            const calendar hol_obj(hols_str);
            expiry = hol_obj.add_business_days(
                month_day_year(y, m + 3, 21)
                    .to_datetime()
                    .previous_or_same(week_day_type::WEDNESDAY),
                -1);
            expiry = hol_obj.add_business_days(expiry, 1);
        }
        last_trading_lag = 1;
        break;

    // for TONA future on TFX, last trading date is third Wednesday of the next quaterly delivery month
    // https://www.tfx.co.jp/en/wholesale/products/tona.html
    case future_convention_type::TONA3M:
        hols_str = std::string("TOK");
        if (date_type == future_date_type::FDT_FIXING_START_DATE)
            expiry = calendar(hols_str).add_business_days(
                month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY),
                0);
        else
        {
            const calendar hol_obj(hols_str);
            expiry = hol_obj.add_business_days(
                month_day_year(y, m + 3, 21)
                    .to_datetime()
                    .previous_or_same(week_day_type::WEDNESDAY),
                -1);
            expiry = hol_obj.add_business_days(expiry, 1);
        }
        last_trading_lag =
            0;  // TFX 0b but OSE will be 1b, may need to refactor once OSE launch TONA future
        break;

    // One business day prior to the third Wednesday of the next quarterly Delivery Month
    // https://www.cmegroup.com/trading/interest-rates/files/IR-143_FEDFUNDS_fc_res_web.pdf
    // https://www.cmegroup.com/content/dam/cmegroup/notices/ser/2022/09/SER-9059.pdf
    case future_convention_type::SOFRQ:
        hols_str =
            /*GenConfig::instance(m_ref_info_date).useNoHumpSR3Mat() ? std::string("ZZZ")
                                                                              :*/
            std::string("NSE");
        if (date_type == future_date_type::FDT_FIXING_START_DATE)
            expiry = calendar(hols_str).add_business_days(
                month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY),
                0);
        else
        {
            const calendar hol_obj(hols_str);
            expiry = hol_obj.add_business_days(
                month_day_year(y, m + 3, 21)
                    .to_datetime()
                    .previous_or_same(week_day_type::WEDNESDAY),
                -1);
            expiry = hol_obj.add_business_days(
                expiry,
                1);  // [Anas]: This should be settlelag for the given future, needs refactoring
        }
        last_trading_lag = 1;
        break;

    case future_convention_type::TBILL:
    {
        hols_str = "NYT";
        auto imm_wed =
            month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY);
        if (date_type == future_date_type::FDT_FIXING_START_DATE)
            expiry = calendar(hols_str).add_business_days(imm_wed, 1);
        else
        {
            auto mon_before_imm_wed = imm_wed.previous_or_same(week_day_type::MONDAY);

            expiry = calendar(hols_str).add_business_days(
                mon_before_imm_wed,
                0);  //tbill future settles on the Monday of the third Wednesday, if Mon
        }
        last_trading_lag = 0;
        break;
    }

    // last (ASX) business day of delivery month
    // http://www.asx.com.au/documents/products/30-day-interbank-cash-rate-factsheet.pdf
    case future_convention_type::IB30D:
        expiry = calendar("ASX").add_business_days(month_day_year(y, m + 1, 1).to_datetime(), -1);
        break;

    // last (HSX) business day of delivery month
    // http://www.hkex.com.hk/eng/prod/drprod/hkifo/fut.htm
    case future_convention_type::HSX:
        expiry = calendar("HSX").add_business_days(month_day_year(y, m + 1, 1).to_datetime(), -2);
        last_trading_lag = 0;
        break;

    // https://www.eurexchange.com/blob/1044040/66a52e1419b0b1ad6dc27fd9db041d93/data/2014_11_12_cc_1_history_en.pdf
    case future_convention_type::EONIA:
        expiry = calendar("EUR").add_business_days(month_day_year(y, m + 1, 1).to_datetime(), -1);
        break;

    // (old webpage: http://www.eurexchange.com/exchange-en/products/int/fix-opt/government-bonds/Options-on-Euro-Bund-Futures/15566)
    // https://www.eurex.com/ex-en/markets/int/fix-opt/government-bonds/Options-on-Euro-Bund-Futures-137108
    case future_convention_type::BUND_OPT:
    {
        datetime the_friday = calendar("ERX,NYC")
                                  .add_business_days(month_day_year(y, m, 1).to_datetime(), -3)
                                  .previous_or_same(week_day_type::FRIDAY);
        expiry = calendar("ERX").add_business_days(the_friday, /*0,*/ -1);  // adjust it backwards
        last_trading_lag = 0;
        break;
    }
    // http://www.eurexchange.com/exchange-en/products/int/fix-opt/government-bonds/1st-Friday-Weekly-Options-on-Euro-Bund-Futures/1708728
    // http://www.eurexchange.com/exchange-en/products/int/fix-opt/government-bonds/2nd-Friday-Weekly-Options-on-Euro-Bund-Futures/1701718
    // http://www.eurexchange.com/exchange-en/products/int/fix-opt/government-bonds/3rd-Friday-Weekly-Options-on-Euro-Bund-Futures/1701722
    // http://www.eurexchange.com/exchange-en/products/int/fix-opt/government-bonds/4th-Friday-Weekly-Options-on-Euro-Bund-Futures/1701726
    // http://www.eurexchange.com/exchange-en/products/int/fix-opt/government-bonds/5th-Friday-Weekly-Options-on-Euro-Bund-Futures/1701730
    case future_convention_type::BUND_OPT_1W:
        if (which_week == -1)
            which_week = 1;
        [[fallthrough]];
    case future_convention_type::BUND_OPT_2W:
        if (which_week == -1)
            which_week = 2;
        [[fallthrough]];
    case future_convention_type::BUND_OPT_3W:
        if (which_week == -1)
            which_week = 3;
        [[fallthrough]];
    case future_convention_type::BUND_OPT_4W:
        if (which_week == -1)
            which_week = 4;
        [[fallthrough]];
    case future_convention_type::BUND_OPT_5W:
        if (which_week == -1)
            which_week = 5;
        {
            month_day_year date_prev_month =
                calendar("ERX,NYC").add_business_days(month_day_year(y, m, 1).to_datetime(), -1);
            int            prev_y = date_prev_month.year;
            int            prev_m = date_prev_month.month;
            month_day_year the_friday(month_day_year(prev_y, prev_m, 7 * which_week)
                                          .to_datetime()
                                          .previous_or_same(week_day_type::FRIDAY));
            expiry = calendar("ERX").add_business_days(
                the_friday.to_datetime(), /*0, */ -1);  // adjust it backwards
            if (the_friday.month != prev_m &&
                month_day_year(expiry).month != prev_m)  // but if falls to prev month
                expiry = calendar("ERX").add_business_days(
                    the_friday.to_datetime(), 1);  // adjust it forward
            last_trading_lag = 0;
            break;
        }

    // https://www.theice.com/products/37650311/Options-On-Three-Month-Short-Sterling-Future
    // Friday before the 3rd Wednesday except quarterlies when it's just 3rd Wednesday
    case future_convention_type::STER_OPT:
        expiry = month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY);
        if (m % 3 != 0)  // i.e. not Quarterly - not March/June/Sep/Dec
        {
            expiry = expiry.previous_or_same(week_day_type::FRIDAY);
        }
        last_trading_lag = 0;
        break;

    // https://www.theice.com/products/38527989/Options-on-Three-Month-Euribor-Futures
    // Friday before the 3rd Wednesday except quarterlies when it's 2 business days before 3rd Wednesday
    case future_convention_type::EUR_OPT:
        expiry = month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY);
        if (m % 3 == 0)  // i.e. Quarterly - March/June/Sep/Dec
        {
            expiry = calendar("ERX").add_business_days(expiry, -2);
        }
        else
        {
            expiry = expiry.previous_or_same(week_day_type::FRIDAY);
        }
        last_trading_lag = 0;
        break;

    // https://www.theice.com/products/38541225/One-Year-Mid-Curve-Options-on-Euribor-Futures
    // https://www.theice.com/products/37650332/One-Year-Mid-Curve-Options-On-Short-Sterling-Future
    case future_convention_type::IRMC:
    case future_convention_type::IRMC_CME:
        expiry = month_day_year(y, m, 21)
                     .to_datetime()
                     .previous_or_same(week_day_type::WEDNESDAY)

                     .previous_or_same(week_day_type::FRIDAY);
        last_trading_lag = 0;
        if (convention_type_ ==
            future_convention_type::IRMC_CME)  // If traded in CME, need to check holiday NYT
        {
            expiry =
                calendar(holiday_code(convention_type_))
                    .add_business_days(
                        expiry,
                        /*0,*/
                        -1);  // adjust 0 days, but if "still" on holiday, adjust back to business day
        }
        break;

    // https://www.theice.com/products/37650332/One-Year-Mid-Curve-Options-On-Short-Sterling-Future

    // https://www.theice.com/products/37612653/Long-Bund-Future
    case future_convention_type::BUND:
        expiry = calendar("EUR").add_business_days(
            month_day_year(y, m, 10).to_datetime(), /* 0,*/ 1);  // last trd is -2b
        is_bond_future   = true;
        last_trading_lag = 2;
        hols_str         = std::string("EUR");
        break;

    // https://www.ricksblen.co.uk/documents/shared/rates/bond_futures_and_options_sea11.pdf
    // https://www.theice.com/products/37650336/Long-Gilt-Future
    case future_convention_type::GILT:
        expiry = calendar("LON").add_business_days(month_day_year(y, m + 1, 1).to_datetime(), -1);
        is_bond_future                = true;  // last trd is -2b
        last_trading_lag              = 2;
        hols_str                      = std::string("LON");
        first_deliv_is_first_of_month = true;
        break;

    // https://www.theice.com/products/37650338/Options-On-Long-Gilt-Future
    // case FCNV_GILTO:
    //    break;

    // http://www.jpx.co.jp/english/derivatives/products/jgb/jgbf-options/01.html
    case future_convention_type::JGB_OPT:
        expiry   = calendar("TOK").add_business_days(month_day_year(y, m, 1).to_datetime(), -1);
        hols_str = std::string("TOK");
        last_trading_lag = 0;  // last bd of month prior
        break;

    // http://www.jpx.co.jp/english/derivatives/products/jgb/jgb-futures/01.html
    case future_convention_type::JGB:
        expiry = calendar("TOK").add_business_days(
            month_day_year(y, m, 20).to_datetime(), /*0, */ 1);  // last trd is -5b
        is_bond_future   = true;
        last_trading_lag = 5;
        hols_str         = std::string("TOK");
        break;

    // http://www.jpx.co.jp/english/derivatives/products/jgb/mini-jgb-futures/index.html
    case future_convention_type::JGBMini:
        expiry = calendar("TOK").add_business_days(
            month_day_year(y, m, 20).to_datetime(), 1);  // last trd is -6b
        is_cash_settled  = true;
        last_trading_lag = 6;
        hols_str         = std::string("TOK");
        break;

    // http://www.bursamalaysia.com/market/derivatives/products/financial-derivatives/3-year-malaysian-government-securities-futures-3-fmg3/
    case future_convention_type::IMM_FMG:
        expiry = calendar("KUL").add_business_days(
            month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY), 0);
        is_cash_settled  = true;
        last_trading_lag = 0;
        hols_str         = std::string("KUL");
        break;

    // https://sgxfutures.com/cme/products/products.aspx?view=FNS_02010&typ=FuturesProducts=NLKTR
    case future_convention_type::KTB:
        expiry = calendar("SEO").add_business_days(
            month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::TUESDAY),
            0);  //3rd Tue
        is_cash_settled  = true;
        last_trading_lag = 0;
        hols_str         = std::string("SEO");
        break;

    // http://www.tfex.co.th/en/products/5Y-GB-futures-spec.html
    case future_convention_type::IMM_TGB:
        expiry = calendar("BGK").add_business_days(
            month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY), 0);
        is_cash_settled  = true;
        last_trading_lag = 0;
        hols_str         = std::string("BGK");
        break;

    // http://www.cmegroup.com/trading/interest-rates/files/IR-170_US_Treasury_FO_Fact_Card.pdf
    case future_convention_type::UST:
        expiry = calendar(holiday_code(convention_type_))
                     .add_business_days(month_day_year(y, m + 1, 1).to_datetime(), -1);
        is_bond_future                = true;
        last_trading_lag              = 7;
        hols_str                      = holiday_code(convention_type_);
        first_deliv_is_first_of_month = true;
        break;

    // http://www.cmegroup.com/trading/interest-rates/files/IR-129_US_Treasury_FO_Fact_Card.pdf
    case future_convention_type::USTShort:
    {
        calendar cme(holiday_code(convention_type_));
        expiry = cme.add_business_days(
            cme.add_business_days(month_day_year(y, m + 1, 1).to_datetime(), -1), 3);
        is_bond_future                = true;
        last_trading_lag              = 3;
        hols_str                      = holiday_code(convention_type_);
        first_deliv_is_first_of_month = true;
        break;
    }

    // http://www.cmegroup.com/trading/interest-rates/files/IR-179_USTreasury_FO_Fact_Card.pdf
    case future_convention_type::UST_OPT:
    {
        calendar cme(holiday_code(convention_type_));
        expiry = cme.add_business_days(
            cme.add_business_days(month_day_year(y, m, 1).to_datetime(), -3)
                .previous_or_same(week_day_type::FRIDAY),
            -1);
        last_trading_lag = 3;
        hols_str         = holiday_code(convention_type_);
        break;
    }
#if 0
        case future_convention_type::UST_OPT_1W:
        {
            expiry           = nextWeeklyOptionDate(1, y, m, 0);
            last_trading_lag = 0;
            break;
        }

        case future_convention_type::UST_OPT_2W:
        {
            expiry           = nextWeeklyOptionDate(2, y, m, 0);
            last_trading_lag = 0;
            break;
        }

        case future_convention_type::UST_OPT_3W:
        {
            expiry           = nextWeeklyOptionDate(3, y, m, 0);
            last_trading_lag = 0;
            break;
        }

        case future_convention_type::UST_OPT_4W:
        {
            expiry           = nextWeeklyOptionDate(4, y, m, 0);
            last_trading_lag = 0;
            break;
        }

        case future_convention_type::UST_OPT_5W:
        {
            expiry           = nextWeeklyOptionDate(5, y, m, 0);
            last_trading_lag = 0;
            break;
        }

        case future_convention_type::UST_OPT_1WE:
        {
            //expiry = month_day_year( y, m, 7 ).to_datetime().previous_or_same(week_day_type::WEDNESDAY);
            expiry           = nextWeeklyOptionDate(1, y, m, 3);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_2WE:
        {
            expiry           = nextWeeklyOptionDate(2, y, m, 3);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_3WE:
        {
            expiry           = nextWeeklyOptionDate(3, y, m, 3);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_4WE:
        {
            expiry           = nextWeeklyOptionDate(4, y, m, 3);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_5WE:
        {
            expiry           = nextWeeklyOptionDate(5, y, m, 3);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_1MO:
        {
            expiry           = nextWeeklyOptionDate(1, y, m, 1);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_2MO:
        {
            expiry           = nextWeeklyOptionDate(2, y, m, 1);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_3MO:
        {
            expiry           = nextWeeklyOptionDate(3, y, m, 1);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_4MO:
        {
            expiry           = nextWeeklyOptionDate(4, y, m, 1);
            last_trading_lag = 0;
            break;
        }
        case future_convention_type::UST_OPT_5MO:
        {
            expiry           = nextWeeklyOptionDate(5, y, m, 1);
            last_trading_lag = 0;
            break;
        }
#endif
    // https://www.m-x.ca/produits_taux_int_bax_en.php
    case future_convention_type::IMM_CAD:
        expiry = calendar("TOR").add_business_days(
            calendar("LDN").add_business_days(
                month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::WEDNESDAY),
                -2),
            /*0,*/
            -1);
        break;

    // https://www.m-x.ca/produits_taux_int_cgb_en.php
    // CAN Gov bond futures
    case future_convention_type::CGB:
    {
        calendar tor("TOR");
        expiry = tor.add_business_days(
            tor.add_business_days(month_day_year(y, m + 1, 1).to_datetime(), -1), -7);
        is_bond_future                = true;
        hols_str                      = std::string("TOR");
        last_trading_lag              = 0;
        first_deliv_is_first_of_month = true;
        break;
    }

    // http://www.eurexchange.com/exchange-en/products/int/bond/EURO-STOXX-50--Corporate-Bond-Index-Futures/3171548
    // EURO STOXX 50 Corporate Bond Index Futures - 3rd Friday of delivery month if exchange day else previous exchange day; Cash Settled
    case future_convention_type::SXS5BPI:
    {
        calendar erx("ERX");
        expiry = erx.add_business_days(
            month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::FRIDAY), -1);
        is_cash_settled = true;
        break;
    }

    // 1 SYD bus day preceding 2nd Friday (fml)
    // http://www.asx.com.au/documents/products/90-Day-bank-bill-futures-factsheet.pdf
    case future_convention_type::IMM_AUD:
        expiry = calendar("SYD").add_business_days(
            month_day_year(y, m, 14).to_datetime().previous_or_same(week_day_type::FRIDAY), -1);
        hols_str         = std::string("SYD");
        last_trading_lag = 1;
        is_bond_future   = true;
        break;

    // AUD TSY futures
    //http://www.asx.com.au/documents/products/3-and-10-year-treasury-bond-futures-factsheet.pdf
    case future_convention_type::IMM_AUD_15:
        expiry = calendar("SYD").add_business_days(month_day_year(y, m, 15).to_datetime(), 1);
        // This is cash settled, so we don't treat it as a bond future for these purposes
        is_cash_settled  = true;
        last_trading_lag = 0;
        break;

    // fml: 1st Wednesday after the ninth day of the settlement month
    // http://www.asx.com.au/documents/products/90-day-nz-bank-bill-factsheet.pdf
    case future_convention_type::IMM_NZD:
        expiry = calendar("ACK,WEL").add_business_days(
            month_day_year(y, m, 9).to_datetime().next_or_same(week_day_type::WEDNESDAY), 1);
        // This is cash settled, so we don't treat it as a bond future for these purposes
        break;

    // 3rd Friday; for most EQ futures
    // http://www.cmegroup.com/confluence/display/EPICSANDBOX/Standard+and+Poors+500+Futures
    case future_convention_type::_3FRI:
        expiry = month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::FRIDAY);
        last_trading_lag = 0;  // for SP 500 options one can trade until Friday's open.
        // Not looked at this for now... so will just error if asked for anything except expiry.
        // Feel free to extend this if you know more about equity futures than I do.
        break;

    // 2nd Friday; for some EQ futures
    case future_convention_type::_2FRI:
        expiry = month_day_year(y, m, 14).to_datetime().previous_or_same(week_day_type::FRIDAY);
        last_trading_lag = 1;  // for Nikkei 225, currently the only contract on this
        // Not looked at this for now... so will just error if asked for anything except expiry.
        // Feel free to extend this if you know more about equity futures than I do.
        break;

    // 1st Friday; NFP
    case future_convention_type::_1FRI:
        expiry = month_day_year(y, m, 7).to_datetime().previous_or_same(week_day_type::FRIDAY);
        // Not looked at this for now... so will just error if asked for anything except expiry.
        // Feel free to extend this if you know more about equity futures than I do.
        break;

    // 2nd Thursday; for some EQ Futures (.KS200)
    case future_convention_type::_2THU:
        expiry = month_day_year(y, m, 14).to_datetime().previous_or_same(week_day_type::THURSDAY);
        break;

    // 3rd Thursday; for some EQ Futures (like SPI)
    // https://www.asx.com.au/products/index-derivatives/asx-index-futures-contract-specifications.htm#spi futures
    case future_convention_type::_3THU:
        expiry = month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::THURSDAY);
        break;

    case future_convention_type::TOTEM:
        expiry = calendar(std::string("LON,NYC"))
                     .add_business_days(month_day_year(y, m + 1, 0).to_datetime(), -1);
        break;

    case future_convention_type::B:
    case future_convention_type::B_OPT:
    {
        is_cash_settled = true;
        calendar hols("LDN");

        // Brent changed expiry rules on the March 2016 contract
        if (month_day_year(y, m, 1).to_datetime() >= month_day_year(2016, 3, 1).to_datetime())
            // last bd of the month, penultimate bd of month for dec last trading
            expiry =
                hols.add_business_days(month_day_year(y, m - 1, 1).to_datetime(), m == 2 ? -2 : -1);
        else
            expiry = hols.add_business_days(
                hols.add_business_days(month_day_year(y, m, 1).to_datetime() - 15, -1), -1);

        if (convention_type_ == future_convention_type::B_OPT)
            expiry = hols.add_business_days(expiry, -3);
        break;
    }

    case future_convention_type::SOM:
        is_cash_settled = true;
        expiry          = month_day_year(y, m, 1).to_datetime();
        break;

    case future_convention_type::SOQ:
        is_cash_settled = true;
        expiry          = month_day_year(y, 3 * int((m - 1) / 3) + 1, 1).to_datetime();
        break;

    case future_convention_type::EOM:
        is_cash_settled = true;
        expiry          = month_day_year(y, m, 1).end_of_month().to_datetime();
        break;

    case future_convention_type::EOQ:
        is_cash_settled = true;
        expiry = month_day_year(y, 3 * int((m - 1) / 3 + 1), 1).end_of_month().to_datetime();
        break;

    case future_convention_type::BMF_DOL:
    case future_convention_type::BMF:
    {
        last_trading_lag = 1;  // last trading day is 1b before the expiry
        hols_str         = std::string("BRL");
        calendar hols(hols_str);
        expiry = hols.add_business_days(month_day_year(y, m, 1).to_datetime(), 0);
        break;
    }
    case future_convention_type::DAP:
    {
        last_trading_lag = 1;  // last trading day is 1b before the expiry
        hols_str         = std::string("BRL");
        calendar hols(hols_str);
        expiry = hols.add_business_days(month_day_year(y, m, 15).to_datetime(), 0);
        break;
    }

    case future_convention_type::NONE:
        LOG(WARNING) << "FutConv of type FXCN_NONE asked for Future month_day_year " << y << "-"
                     << m << ". Using first of month";
        expiry = month_day_year(y, m, 1).end_of_month().to_datetime();
        break;

    case future_convention_type::DATEEXPR:
        // special case of a date expression - find the expression and evaluate it
        {
            QUARISMA_CHECK_DEBUG(!date_expression_code_.empty(), "No date expression code detected!");

            //std::string name = date_expression_code_;
            //std::string type = std::string("FutConv");

            std::vector<std::string> fallback;
            switch (date_type)
            {
            case future_date_type::FDT_EXPIRY:
            {
                fallback = {std::string("EXPIRY"), std::string("LTD")};
                break;
            }
            case future_date_type::FDT_LAST_TRADING:
            {
                fallback = {std::string("LTD"), std::string("EXPIRY")};
                break;
            }
            case future_date_type::FDT_FIRST_DELIVERY:
            {
                fallback = {std::string("FDD"), std::string("EXPIRY"), std::string("LTD")};
                break;
            }
            case future_date_type::FDT_FIRST_NOTICE:
            {
                fallback = {
                    std::string("FND"),
                    std::string("FDD"),
                    std::string("Expiry"),
                    std::string("LTD")};
                break;
            }
            default:
                QUARISMA_THROW(
                    "Unknown date expression subtype for [" << date_expression_code_ << "]");
            }
#if 0



                for (auto s : fallback)
                {
                    if (dateexpr::relDateExists(date_expression_code_, type, s))
                    {
                        return dateexpr::evalRelDate(
                            month_day_year(y, m, 1).end_of_month(), date_expression_code_, type, s);
                    }
                }
#endif  // 0
            QUARISMA_THROW("No date expression found [" << date_expression_code_ << "]");
        }

    // http://www.cffex.com.cn/en_new/18-yearCGBFutures.html
    // China Gov bond futures
    case future_convention_type::CGB_CFFEX:
    {
        calendar bej("BEJ");
        expiry = bej.add_business_days(
            month_day_year(y, m, 14).to_datetime().previous_or_same(week_day_type::FRIDAY), 3);
        is_bond_future   = true;
        is_cash_settled  = true;
        hols_str         = "BEJ";
        last_trading_lag = 3;
        first_deliv_lag  = 2;
        break;
    }
    // https://www.nseindia.com/products-services/interest-rate-derivatives-contract-specifications-g-sec
    // NSE India Government Securities Futures
    case future_convention_type::IGB:
    {
        hols_str = std::string("BOM");
        calendar bom(hols_str);
        expiry = bom.add_business_days(
            month_day_year(y, m, 1).end_of_month().to_datetime().previous_or_same(
                week_day_type::THURSDAY),
            -1);
        is_cash_settled  = true;
        is_bond_future   = true;
        last_trading_lag = 0;  // last trading day is same as expiry
        break;
    }

    // SGX FX Futures https://www.sgx.com/derivatives/products/fx?cc=IUPProduct%20Information
    case future_convention_type::SGX_FX:
    {
        // 2 business days prior to the 3rd Wednesday of the contract expiry month

        hols_str = std::string("SGP");
        calendar sgp(hols_str);
        expiry = sgp.add_business_days(
            month_day_year(y, m, 21).to_datetime().previous_or_same(week_day_type::THURSDAY),
            /*-2,*/
            0);
        is_cash_settled  = true;
        last_trading_lag = 0;  // last trading day is same as expiry
        break;
    }

    // SGX FX Futures https://www.sgx.com/derivatives/products/fx?cc=IUPProduct%20Information
    case future_convention_type::SGX_FX_ME:
    {  // 2 business days prior to the last business day of the contract expiry month
        hols_str = std::string("SGP");
        calendar             sgp(hols_str);
        const month_day_year nxt_mnth_start(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1);
        expiry           = sgp.add_business_days(nxt_mnth_start.to_datetime(), -3);
        is_cash_settled  = true;
        last_trading_lag = 0;  // last trading day is same as expiry
        break;
    }

    // SGX SORA Futures https://www.sgxgroup.com/media-centre/20240312-sgx-group-launch-interest-rate-derivatives-2h-2024
    case future_convention_type::SGX_SORA:
    {
        hols_str = std::string("SGP");
        calendar sgp(hols_str);
        expiry           = sgp.add_business_days(month_day_year(y, m, 21).to_datetime(), -1 /*,0*/);
        is_cash_settled  = true;
        last_trading_lag = 0;  // last trading day is same as expiry
        break;
    }
    default:
        QUARISMA_THROW("unsipported future_convention_type");
    }
    switch (date_type)
    {
    case future_date_type::FDT_EXPIRY:
    case future_date_type::FDT_FIXING_START_DATE:
    case future_date_type::FDT_FIRST_NOTICE:
        return expiry;
    case future_date_type::FDT_LAST_TRADING:
        if (last_trading_lag != -1)
        {
            if (!hols_str.empty())
                return calendar(hols_str).add_business_days(expiry, -last_trading_lag);
            else
                return expiry;
        }
        return expiry;
    case future_date_type::FDT_FIRST_DELIVERY:
        if (is_bond_future)
        {
            if (first_deliv_is_first_of_month)
            {
                return calendar(hols_str).add_business_days(
                    month_day_year(y, m, 1).to_datetime(), 1);
            }
            else if (first_deliv_lag != 0 && !hols_str.empty())
            {
                return calendar(hols_str).add_business_days(expiry, -first_deliv_lag);
            }
            return expiry;
        }
        else if (is_cash_settled)
        {
            return expiry;
        }
        else
            throw;
    }

    return datetime();
}

}  // namespace quarisma