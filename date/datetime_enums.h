#pragma once

namespace quarisma
{
/**
 * @enum iso_enum
 * @brief Enumeration of ISO 8601 date and time formats.
 */
enum class iso_date_enum : int
{
    /**< ISO 8601 date and time format with milliseconds. */
    ISO8601_DATETIME_MILLIS = 0,

    /**< ISO 8601 date and time format. */
    ISO8601_DATETIME = 1,

    /**< ISO 8601 date format. */
    ISO8601_DATE = 2,

    /**< ISO 8601 time format with milliseconds. */
    ISO8601_TIME_MILLIS = 3,

    /**< ISO 8601 time format. */
    ISO8601_TIME = 4
};

/**
 * @enum week_day_enum
 * @brief Enumeration of days of the week.
 */
enum class week_day_enum : int
{
    /**< Monday. */
    MONDAY = 1,

    /**< Tuesday. */
    TUESDAY = 2,

    /**< Wednesday. */
    WEDNESDAY = 3,

    /**< Thursday. */
    THURSDAY = 4,

    /**< Friday. */
    FRIDAY = 5,

    /**< Saturday. */
    SATURDAY = 6,

    /**< Sunday. */
    SUNDAY = 7,

    /**< Invalid day. */
    INVALID = -1
};

/**
 * @enum month_enum
 * @brief Enumeration of months of the year.
 */
enum class month_enum : int
{
    /**< January. */
    JANUARY = 1,

    /**< February. */
    FEBRUARY = 2,

    /**< March. */
    MARCH = 3,

    /**< April. */
    APRIL = 4,

    /**< May. */
    MAY = 5,

    /**< June. */
    JUNE = 6,

    /**< July. */
    JULY = 7,

    /**< August. */
    AUGUST = 8,

    /**< September. */
    SEPTEMBER = 9,

    /**< October. */
    OCTOBER = 10,

    /**< November. */
    NOVEMBER = 11,

    /**< December. */
    DECEMBER = 12,

    INVALID = -1
};

enum class frequency_enum : int
{
    INVALID     = -1,
    ANNUAL      = 1,
    SEMI_ANNUAL = 2,
    FOURMONTHLY = 3,
    QUARTERLY   = 4,
    BIMONTHLY   = 6,
    MONTHLY     = 12,
    FOURWEEKLY  = 13,
    BIWEEKLY    = 14,
    WEEKLY      = 15,
    DAILY       = 16
};

enum class tenor_unit_enum : int
{
    INVALID      = -1,
    DAY          = 0,
    BUSINESS_DAY = 1,
    WEEK         = 2,
    MONTH        = 3,
    YEAR         = 4
};

enum class weekend_type_enum : int
{
    /**< No weekends (all days are business days). */
    NONE = 0,

    /**< Only Saturday is considered a weekend. */
    SATURDAY = 1,

    /**< Only Sunday is considered a weekend. */
    SUNDAY = 2,

    /**< Both Saturday and Sunday are considered weekends. */
    SATURDAY_SUNDAY = 3,

    FRIDAY_SATURDAY = 4,

    THURSDAY_FRIDAY = 5,

    //enum for murging
    FRIDAY_SATURDAY_SUNDAY          = 6,
    THURSDAY_FRIDAY_SATURDAY        = 7,
    THURSDAY_FRIDAY_SUNDAY          = 8,
    THURSDAY_FRIDAY_SATURDAY_SUNDAY = 9,

    INVALID = -1
};

//enum class contract_output_format : int
//{
//    DATE    = 0,  //! exact expiry or last delivery date
//    C_M_    = 1,  //! e.g. Z6
//    C_M_YY  = 2,  //! e.g. Z6
//    C_MMM   = 3,  //! e.g. Jun16
//    C_MMMYY = 4,  //! e.g. Jun2016
//};

//enum class future_convention_enum : int
//{
//    NONE = 0,  //!< No convention
//
//    IMM = 1,  //!< 3rd Wednesday
//    IMM_20,   //!< 20th of the month (credit derivatives)
//
//    //one month future
//    FFUND,  //!< Fed Fund; The first/last business day of the calendar month.
//    SOFR,   //!< SOFR 1M; The first/last business day of the calendar month.
//    SONIA,  //!< SONIA 1M The first/last business day of the calendar month.
//    ESTR,   //!< ESTER 1M; The first/last business day of the calendar month. arithmetic average
//
//    SONIA3M,  //!< Sonia 3M Future; 3rd Wednesday (or following London business day) of the next quarterly delivery month
//    SOFR3M,  //!< SOFR 3M Future; 3rd Wednesday (or following NY business day) of the next quarterly delivery month
//    ESTR3M,  //!< ESTR 3M Future; 3rd Wednesday (or following business day) of the next quarterly delivery month
//    TONA3M,  //!< TONA 3M Future; 3rd Wednesday (or following Tokyo business day) of the next quarterly delivery month
//
//    BUND,         //!< Bund/Bobl/Schatz/OAT futures: 10th or next business day after
//    BUND_OPT,     //!< Bund future option (roughly the last Friday of the previous month)
//    BUND_OPT_1W,  //!< First weekly bund future option (1st Friday of the previous month)
//    BUND_OPT_2W,  //!< Second weekly bund future option (2nd Friday of the previous month)
//    BUND_OPT_3W,  //!< Third weekly bund future option (3rd Friday of the previous month)
//    BUND_OPT_4W,  //!< Fourth weekly bund future option (4th Friday of the previous month)
//    BUND_OPT_5W,  //!< Fifth weekly bund future option (5th Friday of the previous month)
//    STER_OPT,  //!< Friday before the 3rd Wednesday except quarterlies when it's just 3rd Wednesday
//    EUR_OPT,  //!< Friday before the 3rd Wednesday except quarterlies when it's 2 business days before the 3rd Wednesday
//    IRMC,     //!< Friday before the 3rd Wednesday
//    IRMC_CME,  //!< Friday before the 3rd Wednesday except it's a CME holiday (i.e., Good Friday) when it's the previous day before that day
//    GILT,      //!< Gilt future: last business day of the contract month
//    JGB,  //!< JGB future: JPY business day on or first business day after the 20th of the contract month
//    JGB_OPT,  //!< Options on (10yr) JGB future: last business day of the previous month
//    JGBMini,  //!< JGB mini future: 6th business day prior to the 20th of the contract month
//    UST,      //!< UST conventions; delivery over calendar month
//    USTShort,  //!< 10year Treasury note conventions; delivery over calendar month (with different last delivery)
//    UST_OPT,      //!< UST Option
//    UST_OPT_1W,   //!< First weekly UST option (1st Friday of the option month)
//    UST_OPT_2W,   //!< Second weekly UST option (2nd Friday of the option month)
//    UST_OPT_3W,   //!< Third weekly UST option (3rd Friday of the option month)
//    UST_OPT_4W,   //!< Fourth weekly UST option (4th Friday of the option month)
//    UST_OPT_5W,   //!< Fifth weekly UST option (5th Friday of the option month)
//    UST_OPT_1WE,  //!< First Wed weekly UST option (1st Wednesday of the option month)
//    UST_OPT_2WE,  //!< Second Wed weekly UST option (2nd Wednesday of the option month)
//    UST_OPT_3WE,  //!< Third Wed weekly UST option (3rd Wednesday of the option month)
//    UST_OPT_4WE,  //!< Fourth Wed weekly UST option (4th Wednesday of the option month)
//    UST_OPT_5WE,  //!< Fifth Wed weekly UST option (5th Wednesday of the option month)
//    UST_OPT_1MO,  //!< First Mon weekly UST option (1st Monday of the option month)
//    UST_OPT_2MO,  //!< Second Mon weekly UST option (2nd Monday of the option month)
//    UST_OPT_3MO,  //!< Third Mon weekly UST option (3rd Monday of the option month)
//    UST_OPT_4MO,  //!< Fourth Mon weekly UST option (4th Monday of the option month)
//    UST_OPT_5MO,  //!< Fifth Mon weekly UST option (5th Monday of the option month)
//    CGB,          //!< Canadian Bond Future conventions
//    SXS5BPI,  //!< EURO STOXX 50 Corporate Bond Index Futures 3rd Friday of delivery month if exchange day else previous exchange day; cash settled
//
//    IMM_CAD,
//    IMM_AUD,     //!< 1 SYD business day preceding 2nd Friday (fpml)
//    IMM_AUD_15,  //!< Business day preceding 15th of the month (AUD TSY future)
//    IMM_NZD,     //!< Wednesday after 9th
//
//    IMM_FMG,    //!< Malaysian Government Securities Futures: 3rd Wednesday; cash settled
//    KTB,        //!< Korean Treasury Bond Futures: 3rd Tuesday; cash settled
//    IMM_TGB,    //!< Thai Gov Bond Futures: 3rd Wednesday; cash settled
//    IGB,        //!< NSE Listed India Bond Future conventions
//    SGX_FX,     //!< SGX Listed FX Futures
//    SGX_FX_ME,  //!< SGX Listed Month End FX Futures
//    SGX_SORA,   //!< SGX Listed SORA Futures
//
//    _3FRI,  //!< 3rd Friday; most EQ futures use this
//    _2FRI,  //!< 3rd Friday; most EQ futures use this
//    _1FRI,  //!< 1st Friday; for NFP
//    _2THU,  //!< 2nd Thursday; some EQ futures use this
//    _3THU,  //!< 3rd Thursday; used mainly by ASX EQ futures
//    IB30D,  //!< AUD IB 30D future; last (ASX) business day of delivery month
//    HSX,    //!< HSX futures, last business day of delivery month
//    TOTEM,  //!< end_of_month on London/New York
//    B,  //!< Brent futures last business day 2 months before delivery month. Pre Apr 2016, 15th calendar day before 1st calendar day of month
//    B_OPT,  //!< Brent futures options   3 business days before brent futures
//
//    SOM,  //!< Start of the month
//    SOQ,  //!< Start of the quarter
//    EOM,  //!< End of the month
//    EOQ,  //!< End of the quarter
//    EOY,  //!< End of the year
//
//    BMF,      //!< Brazil B3 exchange convention   first Brazil business day of the month
//    BMF_DOL,  //!< Brazil B3 exchange convention for dollar adjusted futures. First Brazil business day of the month
//
//    /**
//     * @brief Special case of a FutConv which can be defined using "date expression" language in the DateExpr database.
//     * Expressions required (SubType) which will be setup in the RefInfoDateExpr table using FutConv
//     *   Expiry (FDT_EXPIRY): "relative date" expression from the refdate (contract month) to the expiry (if not present, will default to LTD)
//     *   LTD (FDT_LAST_TRADING): "relative date" expression from the refdate (contract month) to the last trading date (if not present, will default to Expiry)
//     *   FDD (FDT_FIRST_DELIVERY): "relative date" expression from the refdate (contract month) to the first delivery date (if not present, will default to Expiry, and then LTD)
//     *   ContractMonthAdj: "special relative date" case needed for some contracts where the contract month is not associated with the expiry; e.g., FUND, EUA (in date expressions)
//     */
//
//    DATEEXPR,  //!< Date expression
//
//    CGB_CFFEX,  //!< China Bond Future conventions
//
//    TBILL,         //!< Bill Future
//    DAP,           //!< Brazil IPCA inflation futures
//    IMM20_CDS_3M,  //!< 20th of the month quarterly roll (credit derivatives)
//    IMM20_CDS_6M,  //!< 20th of the month semi annual roll (credit derivatives)
//    LAST           //!< Last
//};
//
//enum class future_date_enum : int
//{
//    FDT_EXPIRY = 0,
//    //! Last date on which future can be active (e.g. settlement date, last delivery date)
//    FDT_LAST_TRADING,       //! Last day on which exchange allows trading of futures contract
//    FDT_FIRST_DELIVERY,     //! Relevant for contract physically settled
//    FDT_FIRST_NOTICE,       //! Relevant for contract physically settled
//    FDT_FIXING_START_DATE,  //! Relevant for OIS IR futures. First day of OIS fixing
//};
}  // namespace quarisma
