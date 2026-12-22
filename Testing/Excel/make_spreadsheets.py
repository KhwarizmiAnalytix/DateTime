# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Writes the test spreadsheets of the DateTime Excel add-in into spreadsheets/.

    python make_spreadsheets.py

Each workbook has a "Tests" sheet (one DT.* formula per row, its expected value and PASS
or FAIL) and a "Setup" sheet with the dates and objects the formulas use. Open one in an
Excel that has the add-in loaded, or run them all with
XBind/tools/excel_spreadsheets/run_spreadsheets.ps1 (ctest runs them as
DateTime.bindings.excel_app in a static 64-bit build). Expected values are worked out
here, or taken from the reference cases of Testing/Cxx/TestDayCountFraction.cpp, or from
docs/tenors.md; none is read back from the add-in.
"""

import datetime as dt
import zipfile
from pathlib import Path
from typing import Iterable, Sequence, Union
from xml.sax.saxutils import escape

Value = Union[str, int, float, dt.date]
SetupRow = Union[tuple[str, Value], tuple[str, str, Value, Value]]

OUTPUT = Path(__file__).resolve().parent / "spreadsheets"
ERROR = "error"  # expected value of a formula that must give #VALUE!
FIRST_ROW = 4  # first test row of the "Tests" sheet

# Cell styles, indexes into cellXfs of STYLES
PLAIN, BOLD, DATE = 0, 1, 2


def serial(day: dt.date) -> int:
    return (day - dt.date(1899, 12, 30)).days


def cell(reference: str, value: Value, style: int = PLAIN) -> str:
    """One cell. A str starting with "=" is a formula; a date is shown as a date."""
    if isinstance(value, dt.date):
        value, style = serial(value), DATE
    attributes = f'r="{reference}" s="{style}"'
    if isinstance(value, bool):
        return f'<c {attributes} t="b"><v>{int(value)}</v></c>'
    if isinstance(value, (int, float)):
        return f"<c {attributes}><v>{value!r}</v></c>"
    if value.startswith("="):
        return f"<c {attributes}><f>{escape(value[1:])}</f></c>"
    text = f'<t xml:space="preserve">{escape(value)}</t>'
    return f'<c {attributes} t="inlineStr"><is>{text}</is></c>'


class Workbook:
    """Build paired setup and assertion sheets for the Excel add-in."""

    def __init__(self, title: str) -> None:
        self.title = title
        self.setup_rows: list[SetupRow] = []
        self.tests: list[tuple[str, str, Value]] = []

    def setup(self, label: str, value: Value) -> str:
        """Puts a value or formula on "Setup" and returns the reference to it."""
        self.setup_rows.append((label, value))
        return f"Setup!$B${len(self.setup_rows) + 1}"

    def column(self, label: str, values: Iterable[Value]) -> str:
        """Puts values below each other on "Setup" and returns the range."""
        references = [self.setup(f"{label} {i + 1}", v) for i, v in enumerate(values)]
        return f"{references[0]}:{references[-1].split('!')[1]}"

    def table(self, label: str, rows: Iterable[tuple[Value, Value]]) -> str:
        """Puts a two-column table on "Setup" (columns C and D)."""
        start = len(self.setup_rows) + 2
        for i, (first, second) in enumerate(rows):
            self.setup_rows.append((f"{label} {i + 1}", "", first, second))
        return f"Setup!$C${start}:$D${len(self.setup_rows) + 1}"

    def test(self, case: str, formula: str, expected: Value) -> None:
        self.tests.append((case, formula, expected))

    def tests_sheet(self) -> str:
        last = FIRST_ROW + len(self.tests) - 1
        results = f"E{FIRST_ROW}:E{last}"
        rows = [
            [
                cell("A1", "Failed", BOLD),
                cell("B1", f'={len(self.tests)}-COUNTIF({results},"PASS")'),
                cell("C1", "Tests", BOLD),
                cell("D1", len(self.tests)),
            ],
            [],
            [
                cell(f"{c}3", text, BOLD)
                for c, text in zip(
                    "ABCDE", ("Case", "Formula", "Actual", "Expected", "Result")
                )
            ],
        ]
        for i, (case, formula, expected) in enumerate(self.tests):
            r = FIRST_ROW + i
            a, x = f"C{r}", f"D{r}"
            # #NAME? (no add-in) must not count as the expected error, hence ERROR.TYPE
            result = (
                f'=IF({x}="{ERROR}",'
                f'IF(ISERROR({a}),IF(ERROR.TYPE({a})=3,"PASS","FAIL"),"FAIL"),'
                f'IF(ISERROR({a}),"FAIL",'
                f'IF(ISNUMBER({x}),IF(ABS({a}-{x})<1E-12,"PASS","FAIL"),'
                f'IF({a}={x},"PASS","FAIL"))))'
            )
            style = DATE if isinstance(expected, dt.date) else PLAIN
            rows.append(
                [
                    cell(f"A{r}", case),
                    cell(f"B{r}", " " + formula),  # shown as text, not calculated
                    cell(a, "=" + formula, style),
                    cell(x, expected),
                    cell(f"E{r}", result),
                ]
            )
        colours = (
            f'<conditionalFormatting sqref="{results}">'
            '<cfRule type="cellIs" dxfId="0" priority="1" operator="equal">'
            '<formula>"PASS"</formula></cfRule>'
            '<cfRule type="cellIs" dxfId="1" priority="2" operator="equal">'
            '<formula>"FAIL"</formula></cfRule></conditionalFormatting>'
        )
        # Long convention names need room in both the actual and expected columns.
        text_width = max(
            (len(x) + 4 for _, _, x in self.tests if isinstance(x, str)), default=0
        )
        return sheet(
            rows, (46, 70, max(24, text_width), max(14, text_width), 8), colours
        )

    def setup_sheet(self) -> str:
        rows = [[cell("A1", "Name", BOLD), cell("B1", "Value", BOLD)]]
        for i, (label, *values) in enumerate(self.setup_rows):
            r = i + 2
            rows.append(
                [cell(f"A{r}", label)]
                + [cell(f"{c}{r}", v) for c, v in zip("BCD", values) if v != ""]
            )
        return sheet(rows, (28, 44, 14, 14))

    def save(self, name: str) -> None:
        OUTPUT.mkdir(exist_ok=True)
        parts = {
            "[Content_Types].xml": CONTENT_TYPES,
            "_rels/.rels": ROOT_RELS,
            "xl/workbook.xml": WORKBOOK,
            "xl/_rels/workbook.xml.rels": WORKBOOK_RELS,
            "xl/styles.xml": STYLES,
            "xl/worksheets/sheet1.xml": self.tests_sheet(),
            "xl/worksheets/sheet2.xml": self.setup_sheet(),
        }
        path = OUTPUT / name
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
            for part, text in parts.items():
                # A fixed time stamp: the same content gives the same file
                info = zipfile.ZipInfo(part, date_time=(2026, 1, 1, 0, 0, 0))
                info.compress_type = zipfile.ZIP_DEFLATED
                archive.writestr(info, HEADER + text)
        print(f"{path.name}: {len(self.tests)} tests")


def sheet(rows: Iterable[Iterable[str]], widths: Sequence[int], extra: str = "") -> str:
    columns = "".join(
        f'<col min="{i}" max="{i}" width="{w}" customWidth="1"/>'
        for i, w in enumerate(widths, 1)
    )
    data = "".join(
        f'<row r="{i}">{"".join(cells)}</row>' for i, cells in enumerate(rows, 1)
    )
    return (
        f'<worksheet xmlns="{MAIN}"><cols>{columns}</cols>'
        f"<sheetData>{data}</sheetData>{extra}</worksheet>"
    )


HEADER = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
MAIN = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
RELS = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
PACKAGE = "http://schemas.openxmlformats.org/package/2006"
TYPE = "application/vnd.openxmlformats-officedocument.spreadsheetml"

CONTENT_TYPES = (
    f'<Types xmlns="{PACKAGE}/content-types">'
    '<Default Extension="rels" '
    'ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
    '<Default Extension="xml" ContentType="application/xml"/>'
    f'<Override PartName="/xl/workbook.xml" ContentType="{TYPE}.sheet.main+xml"/>'
    f'<Override PartName="/xl/styles.xml" ContentType="{TYPE}.styles+xml"/>'
    f'<Override PartName="/xl/worksheets/sheet1.xml" '
    f'ContentType="{TYPE}.worksheet+xml"/>'
    f'<Override PartName="/xl/worksheets/sheet2.xml" '
    f'ContentType="{TYPE}.worksheet+xml"/>'
    "</Types>"
)
ROOT_RELS = (
    f'<Relationships xmlns="{PACKAGE}/relationships">'
    f'<Relationship Id="rId1" Type="{RELS}/officeDocument" Target="xl/workbook.xml"/>'
    "</Relationships>"
)
WORKBOOK = (
    f'<workbook xmlns="{MAIN}" xmlns:r="{RELS}"><sheets>'
    '<sheet name="Tests" sheetId="1" r:id="rId1"/>'
    '<sheet name="Setup" sheetId="2" r:id="rId2"/>'
    '</sheets><calcPr fullCalcOnLoad="1"/></workbook>'
)
WORKBOOK_RELS = (
    f'<Relationships xmlns="{PACKAGE}/relationships">'
    f'<Relationship Id="rId1" Type="{RELS}/worksheet" Target="worksheets/sheet1.xml"/>'
    f'<Relationship Id="rId2" Type="{RELS}/worksheet" Target="worksheets/sheet2.xml"/>'
    f'<Relationship Id="rId3" Type="{RELS}/styles" Target="styles.xml"/>'
    "</Relationships>"
)


def fill(colour: str) -> str:
    return (
        f'<dxf><fill><patternFill><bgColor rgb="{colour}"/></patternFill></fill></dxf>'
    )


STYLES = (
    f'<styleSheet xmlns="{MAIN}">'
    '<fonts count="2"><font><sz val="11"/><name val="Calibri"/></font>'
    '<font><b/><sz val="11"/><name val="Calibri"/></font></fonts>'
    '<fills count="2"><fill><patternFill patternType="none"/></fill>'
    '<fill><patternFill patternType="gray125"/></fill></fills>'
    '<borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border>'
    "</borders>"
    '<cellStyleXfs count="1"><xf/></cellStyleXfs>'
    '<cellXfs count="3"><xf xfId="0"/>'
    '<xf xfId="0" fontId="1" applyFont="1"/>'
    '<xf xfId="0" numFmtId="14" applyNumberFormat="1"/></cellXfs>'
    '<cellStyles count="1"><cellStyle name="Normal" xfId="0" builtinId="0"/>'
    "</cellStyles>"
    f'<dxfs count="2">{fill("FFC6EFCE")}{fill("FFFFC7CE")}</dxfs>'
    "</styleSheet>"
)


# ------------------------------------------------------------------------ day counts
D = dt.date
HOLIDAYS = [D(2026, 12, 25), D(2027, 1, 1)]


def business_days(
    start: dt.date, end: dt.date, holidays: Sequence[dt.date] = HOLIDAYS
) -> int:
    """Weekdays that are no holiday in [start, end)."""
    days = (start + dt.timedelta(i) for i in range((end - start).days))
    return sum(d.weekday() < 5 and d not in holidays for d in days)


# The text that DT.DAY_COUNT_FRACTION.NEW reads, for each day count of the workbook
DAY_COUNT_TEXT = {
    "ACT_360": "ACT/360",
    "ACT_365": "ACT/365.FIXED",
    "ACT_364": "ACT/364",
    "ACT_365_25": "ACT/365.25",
    "B_1_1": "1/1",
    "B_1_2": "1/2",
    "B_1_4": "1/4",
    "B_30_360": "30/360",
    "B_30U_360": "30U/360 EOM",
    "B_30E_360": "30E/360",
    "ACT_ACT": "ACT/ACT.ISDA",
    "NL_365": "NL/365",
    "BUS_252": "BUS/252",
    "B_30E_360_ISDA": "30E/360.ISDA",
    "ACT_ACT_ICMA": "ACT/ACT.ICMA",
}


def day_counts() -> Workbook:
    """Build the day-count workbook from independently calculated examples."""
    book = Workbook("day_count_fraction")

    def rule(name: str) -> str:
        return book.setup(name, f'=DT.DAY_COUNT_FRACTION.NEW("{DAY_COUNT_TEXT[name]}")')

    start = book.setup("start", D(2026, 1, 1))
    end = book.setup("end", D(2026, 7, 1))
    days = 181
    act360 = rule("ACT_360")
    from_text = book.setup(
        "from ACT/360", '=DT.DAY_COUNT_FRACTION.FROM_STRING("ACT/360")'
    )

    # Both Excel names, with and without the optional context
    for name in ("DT.YEARFRAC", "DT.DAY_COUNT_FRACTION.FRACTION"):
        book.test(f"{name}: two dates", f"{name}({act360},{start},{end})", days / 360)
        book.test(
            f"{name}: blank context", f"{name}({act360},{start},{end},)", days / 360
        )
        book.test(
            f"{name}: reversed dates", f"{name}({act360},{end},{start})", -days / 360
        )
        book.test(f"{name}: equal dates", f"{name}({act360},{start},{start})", 0)
    book.test(
        "FROM_STRING object", f"DT.YEARFRAC({from_text},{start},{end})", days / 360
    )
    book.test("TO_STRING", f"DT.DAY_COUNT_FRACTION.TO_STRING({act360})", "ACT/360")

    for name, expected in (
        ("ACT_365", days / 365),
        ("ACT_364", days / 364),
        ("ACT_365_25", days / 365.25),
        ("B_1_1", 1),
        ("B_1_2", 0.5),
        ("B_1_4", 0.25),
    ):
        book.test(name, f"DT.YEARFRAC({rule(name)},{start},{end})", expected)

    # End of February to end of March tells the 30/360 family apart
    feb = book.setup("end of February 2024", D(2024, 2, 29))
    mar = book.setup("end of March 2024", D(2024, 3, 31))
    for name, expected in (
        ("B_30_360", 32 / 360),
        ("B_30U_360", 30 / 360),
        ("B_30E_360", 31 / 360),
    ):
        book.test(
            f"{name}: February to March",
            f"DT.YEARFRAC({rule(name)},{feb},{mar})",
            expected,
        )

    mid23 = book.setup("mid 2023", D(2023, 7, 1))
    mid24 = book.setup("mid 2024", D(2024, 7, 1))
    book.test(
        "ACT_ACT: each year over its own length",
        f"DT.YEARFRAC({rule('ACT_ACT')},{mid23},{mid24})",
        184 / 365 + 182 / 366,
    )
    feb1 = book.setup("1 February 2024", D(2024, 2, 1))
    mar1 = book.setup("1 March 2024", D(2024, 3, 1))
    book.test(
        "NL_365: leap day not counted",
        f"DT.YEARFRAC({rule('NL_365')},{feb1},{mar1})",
        28 / 365,
    )

    # BUS/252 names its registered calendar in its text
    holidays = book.column("holiday", HOLIDAYS)
    calendar = book.setup(
        "calendar", f'=DT.CALENDAR.FROM_HOLIDAYS("SATURDAY_SUNDAY",{holidays})'
    )
    registered = book.setup(
        "BUS calendar registered", f'=DT.CALENDAR.REGISTER_CALENDAR("XLBUS",{calendar})'
    )
    bus = book.setup(
        "BUS_252", f'=DT.DAY_COUNT_FRACTION.NEW(IF({registered},"BUS/252,XLBUS"))'
    )
    dec, jan = D(2026, 12, 1), D(2027, 1, 4)
    a, b = book.setup("BUS start", dec), book.setup("BUS end", jan)
    book.test("BUS_252", f"DT.YEARFRAC({bus},{a},{b})", business_days(dec, jan) / 252)

    # A context changes the answer
    isda = rule("B_30E_360_ISDA")
    jan31 = book.setup("31 January 2024", D(2024, 1, 31))
    maturity = book.setup(
        "maturity context", f'=DT.DAY_COUNT_CONTEXT.MAKE("maturity_date",{feb})'
    )
    for name in ("DT.YEARFRAC", "DT.DAY_COUNT_FRACTION.FRACTION"):
        book.test(f"{name}: 30E/360 ISDA", f"{name}({isda},{jan31},{feb})", 30 / 360)
        book.test(
            f"{name}: 30E/360 ISDA at maturity",
            f"{name}({isda},{jan31},{feb},{maturity})",
            29 / 360,
        )

    # ACT/ACT ICMA needs the coupon periods
    icma = rule("ACT_ACT_ICMA")
    half_years = book.table(
        "half year",
        [(D(2025, 7, 15), D(2026, 1, 15)), (D(2026, 1, 15), D(2026, 7, 15))],
    )
    semiannual = book.setup(
        "semiannual context",
        '=DT.DAY_COUNT_CONTEXT.MAKE("reference_periods",'
        f'{half_years},"coupons_per_year",2)',
    )
    p0 = book.setup("coupon date", D(2025, 7, 15))
    p1 = book.setup("next coupon date", D(2026, 1, 15))
    p2 = book.setup("coupon date after", D(2026, 7, 15))
    for name in ("DT.YEARFRAC", "DT.DAY_COUNT_FRACTION.FRACTION"):
        book.test(
            f"{name}: ICMA one period", f"{name}({icma},{p1},{p2},{semiannual})", 0.5
        )
        book.test(
            f"{name}: ICMA two periods", f"{name}({icma},{p0},{p2},{semiannual})", 1
        )
        book.test(f"{name}: ICMA without context", f"{name}({icma},{p1},{p2})", ERROR)

    book.test(
        "Unknown day count name",
        'DT.DAY_COUNT_FRACTION.FROM_STRING("NOPE/999")',
        ERROR,
    )
    book.test(
        "BUS/252 without a calendar", 'DT.DAY_COUNT_FRACTION.NEW("BUS/252")', ERROR
    )
    # The text of a day count stands for the day count; a text with a colon is an object
    # name
    book.test(
        "Text where an object is expected",
        f'DT.YEARFRAC("ACT/360",{start},{end})',
        days / 360,
    )
    book.test(
        "Text that is no day count",
        f'DT.YEARFRAC("NOPE/999",{start},{end})',
        ERROR,
    )
    book.test(
        "Text with a colon is an object name",
        f'DT.YEARFRAC("day_count_fraction:gone-1",{start},{end})',
        ERROR,
    )
    return book


# ------------------------------------------------------------------------- calendars
def calendars() -> Workbook:
    book = Workbook("calendars")
    holidays = book.column("holiday", HOLIDAYS)
    cal = book.setup(
        "calendar", f'=DT.CALENDAR.FROM_HOLIDAYS("SATURDAY_SUNDAY",{holidays})'
    )

    on = book.setup
    thu = on("24 December", D(2026, 12, 24))
    xmas = on("Christmas", D(2026, 12, 25))
    sat = on("26 December", D(2026, 12, 26))
    mon = on("28 December", D(2026, 12, 28))
    newyear = on("New Year", D(2027, 1, 1))

    f = "DT.CALENDAR."
    book.test("Holiday is no business day", f"{f}IS_BUSINESS_DAY({cal},{xmas})", False)
    book.test("Weekday is a business day", f"{f}IS_BUSINESS_DAY({cal},{thu})", True)
    book.test("Saturday is a weekend", f"{f}IS_WEEKEND({cal},{sat})", True)
    book.test(
        "Next business day", f"{f}NEXT_BUSINESS_DAY({cal},{xmas})", D(2026, 12, 28)
    )
    book.test(
        "Previous business day",
        f"{f}PREVIOUS_BUSINESS_DAY({cal},{newyear})",
        D(2026, 12, 31),
    )
    book.test(
        "Add one business day", f"{f}ADD_BUSINESS_DAYS({cal},{thu},1)", D(2026, 12, 28)
    )
    book.test(
        "Subtract one business day",
        f"{f}ADD_BUSINESS_DAYS({cal},{mon},-1)",
        D(2026, 12, 24),
    )

    for i, (first, last) in enumerate(
        (
            (D(2026, 1, 1), D(2026, 2, 1)),
            (D(2026, 12, 1), D(2027, 1, 4)),
            (D(2026, 1, 1), D(2027, 1, 1)),
        ),
        1,
    ):
        a, b = on(f"window {i} from", first), on(f"window {i} to", last)
        book.test(
            f"Business days, window {i}",
            f"{f}NUMBER_OF_BUSINESS_DAYS({cal},{a},{b})",
            business_days(first, last),
        )

    # Combined calendars: FROM_STRING joins registered names with + (sequence) and ~
    # (union). Each FROM_STRING reads the result of the registrations, so Excel
    # registers first.
    sunday = book.setup("Sunday only", '=DT.CALENDAR.FROM_HOLIDAYS("SUNDAY")')
    registered = book.setup(
        "registered",
        f'=AND(DT.CALENDAR.REGISTER_CALENDAR("XLCAL",{cal}),'
        f'DT.CALENDAR.REGISTER_CALENDAR("XLSUN",{sunday}))',
    )
    sequence = book.setup(
        "sequence", f'=DT.CALENDAR.FROM_STRING(IF({registered},"XLCAL+XLSUN"))'
    )
    union = book.setup(
        "union", f'=DT.CALENDAR.FROM_STRING(IF({registered},"XLCAL~XLSUN"))'
    )
    book.test(
        "Sequence: Saturday closed", f"{f}IS_BUSINESS_DAY({sequence},{sat})", False
    )
    book.test("Union: Saturday open", f"{f}IS_BUSINESS_DAY({union},{sat})", True)
    book.test("Registered", f'{f}IS_REGISTERED(IF({registered},"XLCAL"))', True)
    book.test("Not registered", f'{f}IS_REGISTERED("NOT_REGISTERED")', False)
    book.test("An unknown name", f'{f}FROM_STRING("NOT_REGISTERED")', ERROR)
    return book


# ------------------------------------------------------- business day conventions
ONE = dt.timedelta(1)
BDC_HOLIDAYS = [
    D(2026, 2, 13),
    D(2026, 5, 15),
    D(2026, 5, 25),
    D(2026, 8, 31),
    D(2026, 12, 25),
    D(2026, 12, 28),
    D(2027, 1, 1),
    D(2027, 3, 26),
    D(2027, 6, 30),
]


def is_business_day(d: dt.date) -> bool:
    return d.weekday() < 5 and d not in BDC_HOLIDAYS


def step(d: dt.date, direction: int) -> dt.date:
    d += dt.timedelta(direction)
    while not is_business_day(d):
        d += dt.timedelta(direction)
    return d


def following(d: dt.date) -> dt.date:
    return d if is_business_day(d) else step(d, 1)


def preceding(d: dt.date) -> dt.date:
    return d if is_business_day(d) else step(d, -1)


def mod_following(d: dt.date) -> dt.date:
    r = following(d)
    return r if r.month == d.month else preceding(d)


def mod_preceding(d: dt.date) -> dt.date:
    r = preceding(d)
    return r if r.month == d.month else following(d)


def bi_monthly(d: dt.date) -> dt.date:
    r = following(d)
    return preceding(d) if r.month != d.month or d.day <= 15 < r.day else r


def nearest_following(d: dt.date) -> dt.date:
    if is_business_day(d):
        return d
    return following(d) if d.weekday() in (0, 6) else preceding(d)


def nearest_preceding(d: dt.date) -> dt.date:
    k = 0
    while True:
        for candidate in (d - k * ONE, d + k * ONE):
            if is_business_day(candidate):
                return candidate
        k += 1


def month_start(d: dt.date) -> dt.date:
    return d.replace(day=1)


def month_end(d: dt.date) -> dt.date:
    return (d.replace(day=28) + 4 * ONE).replace(day=1) - ONE


def weekdays_of(d: dt.date, weekday: int) -> list[dt.date]:
    first = month_start(d)
    first += ONE * ((weekday - first.weekday()) % 7)
    days = (first + 7 * k * ONE for k in range(5))
    return [x for x in days if x.month == d.month]


def imm(d: dt.date) -> dt.date:
    return weekdays_of(d, 2)[2]


def sfe(d: dt.date) -> dt.date:
    return weekdays_of(d, 4)[1]


def imm_cds(d: dt.date) -> dt.date:
    for year in (d.year, d.year + 1):
        for month in (3, 6, 9, 12):
            if D(year, month, 20) >= d:
                return D(year, month, 20)
    raise AssertionError(d)


def tbill(d: dt.date) -> dt.date:
    monday = d - ONE * d.weekday()
    return monday if is_business_day(monday) else monday + ONE


BDC_RULES = {
    "UNADJUSTED": lambda d: d,
    "FOLLOWING": following,
    "PRECEDING": preceding,
    "MODIFIED_FOLLOWING": mod_following,
    "MODIFIED_PRECEDING": mod_preceding,
    "MODIFIED_FOLLOWING_BI_MONTHLY": bi_monthly,
    "NEAREST_FOLLOWING": nearest_following,
    "NEAREST_PRECEDING": nearest_preceding,
    "EOM": month_end,
    "FIRST_DAY": month_start,
    "EOM,XLBDC": lambda d: preceding(month_end(d)),
    "FIRST_BUSINESS_DAY": lambda d: following(month_start(d)),
    "IMM": imm,
    # No GBLO, CATO or CAMO calendar is registered: two London weekdays before IMM is
    # Monday.
    "IMMCAD": lambda d: imm(d) - 2 * ONE,
    "IMMCDS": imm_cds,
    "IMMAUD": lambda d: step(sfe(d), -1),
    "IMMNZD": lambda d: next(w for w in weekdays_of(d, 2) if w.day > 9),
    "FRN": mod_following,
    "SFE": sfe,
    "TBILL": tbill,
}
BDC_NEED_CALENDAR = {
    "FOLLOWING", "PRECEDING", "MODIFIED_FOLLOWING", "MODIFIED_PRECEDING",
    "MODIFIED_FOLLOWING_BI_MONTHLY", "NEAREST_FOLLOWING", "NEAREST_PRECEDING",
    "FIRST_BUSINESS_DAY", "FRN", "TBILL",
}  # fmt: skip
# The text of each convention. IMMCAD reads GBLO, CATO and CAMO from the registry (none
# is registered); IMMAUD reads AUSY, which the workbook registers.
BDC_TEXT = {
    "UNADJUSTED": "NONE",
    "FOLLOWING": "FOLLOWING,XLBDC", "PRECEDING": "PRECEDING,XLBDC",
    "MODIFIED_FOLLOWING": "MODFOLLOWING,XLBDC",
    "MODIFIED_PRECEDING": "MODPRECEDING,XLBDC",
    "MODIFIED_FOLLOWING_BI_MONTHLY": "MODIFIED_FOLLOWING_BI_MONTHLY,XLBDC",
    "NEAREST_FOLLOWING": "NEAREST_FOLLOWING,XLBDC",
    "NEAREST_PRECEDING": "NEAREST_PRECEDING,XLBDC",
    "EOM": "EOM", "FIRST_DAY": "FIRST_DAY",
    "EOM,XLBDC": "EOM,XLBDC",
    "FIRST_BUSINESS_DAY": "FIRST_BUSINESS_DAY,XLBDC", "IMM": "IMM", "IMMCAD": "IMMCAD",
    "IMMCDS": "IMMCDS", "IMMAUD": "IMMAUD", "IMMNZD": "IMMNZD", "FRN": "FRN,XLBDC",
    "SFE": "SFE", "TBILL": "TBILL,XLBDC",
}  # fmt: skip
# A Saturday, a holiday Monday, a holiday Friday, a Sunday and a plain Wednesday
BDC_PROBES = [
    D(2026, 8, 29),
    D(2026, 8, 31),
    D(2026, 5, 15),
    D(2026, 5, 17),
    D(2026, 9, 2),
]


def conventions() -> Workbook:
    """Every convention, made from its text, and rolling by a tenor."""
    book = Workbook("business_day_convention")
    holidays = book.column("holiday", BDC_HOLIDAYS)
    calendar = book.setup(
        "calendar", f'=DT.CALENDAR.FROM_HOLIDAYS("SATURDAY_SUNDAY",{holidays})'
    )
    # The text of a convention names its calendar; it is read after the registrations.
    registered = book.setup(
        "registered",
        f'=AND(DT.CALENDAR.REGISTER_CALENDAR("XLBDC",{calendar}),'
        f'DT.CALENDAR.REGISTER_CALENDAR("AUSY",{calendar}))',
    )
    days: dict[dt.date, str] = {}

    def on(d: dt.date) -> str:
        if d not in days:
            days[d] = book.setup(d.isoformat(), d)
        return days[d]

    new = "DT.BUSINESS_DAY_CONVENTION."

    def convention(name: str) -> str:
        return book.setup(name, f'={new}NEW(IF({registered},"{BDC_TEXT[name]}"))')

    for name, rule in BDC_RULES.items():
        handle = convention(name)
        book.test(f"{name}: reads back", f"{new}TO_STRING({handle})", BDC_TEXT[name])
        if name in BDC_NEED_CALENDAR:
            bare = BDC_TEXT[name].split(",")[0]
            book.test(f"{name}: needs a calendar", f'{new}NEW("{bare}")', ERROR)
        for d in BDC_PROBES:
            book.test(
                f"{name}: {d.isoformat()}", f"{new}ADJUST({handle},{on(d)})", rule(d)
            )

    # Text names a convention too, with no calendar made first
    adjust = "DT.BUSINESS_DAY_CONVENTION.ADJUST"
    for text, rule in (("NONE", BDC_RULES["UNADJUSTED"]), ("EOM", month_end),
                       ("IMM", imm), ("SFE", BDC_RULES["SFE"]),
                       ("IMMCDS", imm_cds), ("FIRST_DAY", month_start)):  # fmt: skip
        d = D(2026, 8, 29)
        book.test(f"text {text}", f'{adjust}("{text}",{on(d)})', rule(d))
    made = book.setup("IMM from text", '=DT.BUSINESS_DAY_CONVENTION.FROM_STRING("IMM")')
    book.test(
        "IMM object from FROM_STRING",
        f"{adjust}({made},{on(D(2026, 8, 29))})",
        imm(D(2026, 8, 29)),
    )

    # Rolling by a tenor: FRN keeps the last business day, modified following does not
    frn, mf = convention("FRN"), convention("MODIFIED_FOLLOWING")
    start, may29 = D(2026, 4, 30), D(2026, 5, 29)
    for case, formula, expected in (
        ("FRN 1M", f'{new}ROLL({frn},{on(start)},"1M")', D(2026, 5, 29)),
        ("FRN 4M", f'{new}ROLL({frn},{on(start)},"4M")', D(2026, 8, 28)),
        ("FRN -1M", f'{new}ROLL({frn},{on(start)},"-1M")', D(2026, 3, 31)),
        ("FRN 5D", f'{new}ROLL({frn},{on(start)},"5D")', D(2026, 5, 5)),
        ("FRN keeps the last business day",
         f'{new}ROLL({frn},{on(may29)},"1M")', D(2026, 6, 30)),
        ("modified following does not",
         f'{new}ROLL({mf},{on(may29)},"1M")', D(2026, 6, 29)),
    ):  # fmt: skip
        book.test(case, formula, expected)

    # A market tenor is the text of a cell, whatever its kind
    roll = "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR"
    jan31 = on(D(2027, 1, 31))
    for tenor, expected in (
        ("0IM", D(2027, 1, 20)),
        ("1IM", D(2027, 2, 17)),
        ("2IM", D(2027, 3, 17)),
    ):
        book.test(f"roll by {tenor}", f'{roll}("IMM",{jan31},"{tenor}")', expected)
    book.test("1IM requires an IMM convention", f'{roll}("NONE",{jan31},"1IM")', ERROR)
    book.test(
        "roll by 1M, as a market tenor",
        f'{roll}({frn},{on(start)},"1M")',
        D(2026, 5, 29),
    )
    book.test("a policy meeting does not roll", f'{roll}("NONE",{jan31},"1ECB")', ERROR)

    # Exercise references to text cells as both the convention and the tenor.
    none = book.setup("unadjusted text", "NONE")
    duration = book.setup("duration text", "3M")
    market = book.setup("market tenor text", "1IM")
    book.test(
        "Roll by a duration from a cell",
        f"DT.BUSINESS_DAY_CONVENTION.ROLL({none},{jan31},{duration})",
        D(2027, 4, 30),
    )
    book.test(
        "Roll by a market tenor from a cell",
        f"{roll}({made},{jan31},{market})",
        D(2027, 2, 17),
    )
    book.test(
        "A market label is not a duration", f"{new}ROLL({frn},{jan31},{market})", ERROR
    )

    book.test("a calendar is needed", f'{new}NEW("FOLLOWING")', ERROR)
    book.test("an unknown name", f'{new}NEW("BOGUS")', ERROR)
    book.test(
        "a calendar it does not take",
        f'{new}NEW(IF({registered},"FIRST_DAY,XLBDC"))',
        ERROR,
    )
    book.test(
        "EOM skips the holiday and weekend",
        f'{adjust}(IF({registered},"EOM,XLBDC"),{on(D(2026, 8, 3))})',
        D(2026, 8, 28),
    )
    book.test("an unknown text", f'{adjust}("BOGUS",{jan31})', ERROR)
    book.test(
        "text that is a calendar name only",
        f'{adjust}("FOLLOWING,NOT_REGISTERED",{jan31})',
        ERROR,
    )
    return book


# ------------------------------------------------------------------------- tenors
def tenors() -> Workbook:
    """A market tenor is the text of a cell: 3M, 1ECB, Z27, BJAN, ON, 2IM."""
    book = Workbook("tenor")
    t = "DT.MARKET_TENOR."
    duration = book.setup("duration text", "3M")
    policy = book.setup("policy meeting text", "1ECB")
    invalid = book.setup("invalid tenor text", "3Q")
    book.test("Duration from a cell", f"{t}TO_STRING({duration})", "3m")
    book.test("Policy meeting from a cell", f"{t}TO_STRING({policy})", "1ECB")
    book.test("Invalid tenor from a cell", f"{t}TO_STRING({invalid})", ERROR)
    book.test("Canonical duration case", f'EXACT({t}TO_STRING({duration}),"3m")', True)

    # market_tenor_kind is not bound: a label shows its kind by the functions that read
    # it. A duration, an IMM offset and a policy meeting have none of them: OTHER.
    saturday_sunday = book.setup(
        "calendar", '=DT.CALENDAR.FROM_HOLIDAYS("SATURDAY_SUNDAY")'
    )
    trade = book.setup("trade date", D(2027, 1, 8))

    def kind_of(text: str) -> str:
        on = f'"{text}",{trade},{saturday_sunday},2'
        return (
            f'IF(ISNUMBER({t}YEAR("{text}")),"FUTURE",'
            f'IF(ISNUMBER({t}MONTH_BOUNDARY("{text}",2027)),"NAMED_MONTH",'
            f"IF(OR(ISNUMBER({t}SETTLEMENT_START({on})),ISNUMBER({t}SPOT_DATE({on}))),"
            '"SETTLEMENT","OTHER")))'
        )

    for text, kind in (
        ("3M", "DURATION"), ("-2B", "DURATION"), ("1Y", "DURATION"), ("2W", "DURATION"),
        ("ON", "SETTLEMENT"), ("TN", "SETTLEMENT"), ("SN", "SETTLEMENT"),
        ("SPOT", "SETTLEMENT"),
        ("0IM", "IMM"), ("+1IM", "IMM"), ("-2IM", "IMM"),
        ("Z27", "FUTURE"), ("DEC27", "FUTURE"), ("H27", "FUTURE"), ("MAR27", "FUTURE"),
        ("BJAN", "NAMED_MONTH"), ("EOCT", "NAMED_MONTH"),
        ("1ECB", "POLICY_MEETING"), ("-1ECB", "POLICY_MEETING"),
    ):  # fmt: skip
        shown = kind if kind in ("FUTURE", "NAMED_MONTH", "SETTLEMENT") else "OTHER"
        book.test(f"kind of {text}", kind_of(text), shown)

    for text, label in (
        ("dec27", "Z27"), ("DEC27", "Z27"), ("mar27", "H27"), ("H27", "H27"),
        ("3M", "3m"), ("-2B", "-2b"), ("1ECB", "1ECB"), ("BOCT", "BOCT"),
        ("eoct", "EOCT"),
    ):  # fmt: skip
        book.test(f"label of {text}", f'{t}TO_STRING("{text}")', label)

    for text, year, month in (
        ("DEC27", 2027, 12),
        ("H27", 2027, 3),
        ("mar28", 2028, 3),
        ("F30", 2030, 1),
    ):
        book.test(f"year of {text}", f'{t}YEAR("{text}")', year)
        book.test(f"month of {text}", f'{t}MONTH("{text}")', month)

    made = book.setup("DEC27 object", '=DT.MARKET_TENOR.FROM_STRING("DEC27")')
    book.test("text equals text", f'{t}EQUAL_TO("DEC27","Z27")', True)
    book.test("different contracts differ", f'{t}EQUAL_TO("Z27","H27")', False)
    book.test("object equals its text", f'{t}EQUAL_TO({made},"Z27")', True)
    book.test("text equals an object", f'{t}EQUAL_TO("dec27",{made})', True)
    book.test("object is a contract", f"{t}YEAR({made})", 2027)
    book.test("same text, same hash", f'{t}HASH("DEC27")-{t}HASH("Z27")', 0)

    book.test("start of October", f'{t}MONTH_BOUNDARY("BOCT",2027)', D(2027, 10, 1))
    book.test("end of October", f'{t}MONTH_BOUNDARY("EOCT",2027)', D(2027, 10, 31))
    book.test(
        "end of February, leap year", f'{t}MONTH_BOUNDARY("EFEB",2028)', D(2028, 2, 29)
    )

    # Settlement dates need a calendar
    book.test(
        "spot", f'{t}SPOT_DATE("SPOT",{trade},{saturday_sunday},2)', D(2027, 1, 12)
    )
    book.test(
        "S/N starts",
        f'{t}SETTLEMENT_START("S/N",{trade},{saturday_sunday},2)',
        D(2027, 1, 12),
    )
    book.test(
        "S/N ends",
        f'{t}SETTLEMENT_END("S/N",{trade},{saturday_sunday},2)',
        D(2027, 1, 13),
    )

    for text in ("3Q", "OCT", "1.5Y", "3 M", "QUARTERLY", "IM", "H2027", "ECB1"):
        book.test(f"{text!r} is no tenor", f'{t}TO_STRING("{text}")', ERROR)
    book.test(
        "text with a colon is an object name",
        f'{t}TO_STRING("market_tenor:gone-1")',
        ERROR,
    )
    book.test("an empty cell is no tenor", f"{t}TO_STRING(Setup!$Z$99)", ERROR)
    return book


if __name__ == "__main__":
    for workbook in (day_counts(), calendars(), conventions(), tenors()):
        workbook.save(f"{workbook.title}.xlsx")
