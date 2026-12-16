# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Writes the test spreadsheets of the DateTime Excel add-in into spreadsheets/.

    python make_spreadsheets.py

Each workbook has a "Tests" sheet (one DT.* formula per row, its expected value and
PASS or FAIL) and a "Setup" sheet with the dates and objects the formulas use. Open one
in an Excel that has the add-in loaded, or run them all with
XSigmaBind/tools/excel_spreadsheets/run_spreadsheets.ps1 (ctest runs them as
DateTime.bindings.excel_app in a static 64-bit build).
Expected values are worked out here, or taken from the reference cases of
Testing/Cxx/TestDayCountFraction.cpp; none is read back from the add-in.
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
        return sheet(rows, (46, 70, 24, 14, 8), colours)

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


def day_counts() -> Workbook:
    """Build the day-count workbook from independently calculated examples."""
    book = Workbook("day_count_fraction")

    def rule(name: str, *more: str) -> str:
        arguments = ",".join([f'"{name}"', *more])
        return book.setup(name, f"=DT.DAY_COUNT_FRACTION.NEW({arguments})")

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

    # BUS/252 with a calendar
    holidays = book.column("holiday", HOLIDAYS)
    calendar = book.setup(
        "calendar", f'=DT.CALENDAR_SINGLE.NEW("SATURDAY_SUNDAY",{holidays})'
    )
    bus = rule("BUS_252", calendar)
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
        "BUS_252 without a calendar", 'DT.DAY_COUNT_FRACTION.NEW("BUS_252")', ERROR
    )
    book.test(
        "Text where an object is expected",
        f'DT.YEARFRAC("ACT/360",{start},{end})',
        ERROR,
    )
    return book


# ------------------------------------------------------------------------- calendars
def calendars() -> Workbook:
    book = Workbook("calendars")
    holidays = book.column("holiday", HOLIDAYS)
    cal = book.setup(
        "calendar", f'=DT.CALENDAR_SINGLE.NEW("SATURDAY_SUNDAY",{holidays})'
    )

    on = book.setup
    thu = on("24 December", D(2026, 12, 24))
    xmas = on("Christmas", D(2026, 12, 25))
    sat = on("26 December", D(2026, 12, 26))
    mon = on("28 December", D(2026, 12, 28))
    newyear = on("New Year", D(2027, 1, 1))

    f = "DT.CALENDAR_SINGLE."
    book.test("Weekend type", f"{f}WEEKEND_TYPE({cal})", "SATURDAY_SUNDAY")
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

    sunday = book.setup("Sunday only", '=DT.CALENDAR_SINGLE.NEW("SUNDAY")')
    # The two members next to each other, as the range the constructors take
    pair = [book.setup("member 1", f"={cal}"), book.setup("member 2", f"={sunday}")]
    members = f"{pair[0]}:{pair[1].split('!')[1]}"
    sequence = book.setup("sequence", f"=DT.CALENDAR_SEQUENCE.NEW({members})")
    union = book.setup("union", f"=DT.CALENDAR_UNION.NEW({members})")
    book.test(
        "Sequence: Saturday closed",
        f"DT.CALENDAR_SEQUENCE.IS_BUSINESS_DAY({sequence},{sat})",
        False,
    )
    book.test(
        "Union: Saturday open",
        f"DT.CALENDAR_UNION.IS_BUSINESS_DAY({union},{sat})",
        True,
    )

    script = book.setup("script", "fixed 01-01 following\neaster -2\nlast Mon 5")
    rules = book.setup("generator", f"=DT.CALENDAR_GENERATOR.NEW({script})")
    generated = f"DT.CALENDAR_GENERATOR.GENERATE({rules},2023,2023)"
    book.test("Generator: number of holidays", f"COUNT({generated})", 3)
    for i, expected in enumerate((D(2023, 1, 2), D(2023, 4, 7), D(2023, 5, 29)), 1):
        book.test(f"Generator: holiday {i}", f"INDEX({generated},{i})", expected)
    return book


if __name__ == "__main__":
    for workbook in (day_counts(), calendars()):
        workbook.save(f"{workbook.title}.xlsx")
