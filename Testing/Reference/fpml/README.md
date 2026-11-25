# FpML schedule fixtures

The first three fixtures are unmodified FpML 5.8 confirmation examples from
OpenGamma Strata `v2.12.78`. The fourth is an FpML 5.13 Confirmation
Recommendation 2 example with line endings and trailing whitespace normalized. Original FpML copyright and
public-license notices are retained.

| Fixture | Source | Schedule checks |
| --- | --- | --- |
| `ird-ex01-vanilla-swap.xml` | [Pinned vanilla example](https://github.com/OpenGamma/Strata/blob/v2.12.78/modules/loader/src/test/resources/com/opengamma/strata/loader/fpml/ird-ex01-vanilla-swap.xml) | EUR floating semiannual and fixed annual legs; business-center references, rate fixings, ACT/360 and 30E/360 fractions; no principal exchanges |
| `ird-ex06-xccy-swap.xml` | [Pinned cross-currency example](https://github.com/OpenGamma/Strata/blob/v2.12.78/modules/loader/src/test/resources/com/opengamma/strata/loader/fpml/ird-ex06-xccy-swap.xml) | USD floating and JPY fixed legs; combined calendars and initial/final principal exchanges |
| `ird-ex25-fxnotional-swap.xml` | [Pinned FX-reset example](https://github.com/OpenGamma/Strata/blob/v2.12.78/modules/loader/src/test/resources/com/opengamma/strata/loader/fpml/ird-ex25-fxnotional-swap.xml) | JPY constant-notional and USD FX-linked legs; cross-leg notional reference, independent rate/FX fixings, interim exchange references and all 40 variable-leg principal events |

The official 5.13 fixture is `ird-ex30-fpml-5-13.xml`, copied from
`confirmation/products/interest-rate-derivatives/ird-ex30-swap-comp-avg-relative-date.xml`
in the [FpML 5.13 Recommendation 2 Confirmation archive](https://www.fpml.org/spec/fpml-5-13-8-rec-2/xml/confirmation-5-13_xml.zip).
Its test resolves business-day relative effective dates and relative termination
references, checks the fixed/floating date grids, four grouped floating payments,
24 monthly observations, independent fixing dates and eight compounding periods.
As with the older fixtures, the calendars remain explicit synthetic test calendars.

Archive SHA-256: `52ecd86a6110438438a6dd0dc324a40751b06b5419c63cab92fe402447ceace5`.
The official fixture also passed an offline `xmllint --nonet --noout --schema`
check using the archive's `confirmation/fpml-main-5-13.xsd` and its included/imported
schemas. This proves XML schema validity of that fixture; the legacy test adapter
is described below. The production reader performs this XSD validation at runtime.

`Testing/Cxx/TestFpmlSchedule.cpp` parses the actual XML files at test runtime
with TinyXML2 11.0.0, resolves IDs/`href` references and business-center lists,
and maps the parametric terms into `schedule_parameters::builder()`. The adapter
is local to the tests and supports these examples' date structures, including
the 5.13 relative-date and differing-reset-frequency structures. The existing
public API continues to accept resolved parameters. Embedded cashflow sections
in the cross-currency example are not the oracle: expected date grids and fixing
dates are literal test data, independent of DateTime's schedule generator.
The tests check both legs, every accrual/payment date and rate/FX fixing, first
period year fractions, and principal event dates, types and notional-period links.

All calendars have Saturday/Sunday weekends and these **synthetic** holidays:

| Business center | Explicit holidays |
| --- | --- |
| FRPA | 1995-06-14, 1995-12-14 |
| GBLO | 1994-12-13 |
| JPTO | 2006-01-10, 2006-04-11 |
| USNY | 2006-01-16 |

These lists test calendar selection and reference resolution, without relying on
historical market-holiday data. In the MTM example the first interest-rate fixing
is 2006-01-09 and the first FX fixing is 2006-01-06; the Tokyo holiday causes the
difference. The April calculation/payment date moves from April 11 to April 12.
The constant leg has just initial/final exchanges even though its FpML interim
exchange flag is true, because its notional is constant.

Additional tests insert the optional initial FX-linked notional and check that
only the first FX observation is omitted. Negative cases reject malformed XML,
unknown namespaces/calendars, and broken or wrong-type references. Parsing checks
well-formed XML and the mapped terms; the tests do not perform XSD validation,
currency conversion, notional calculation, cashflow reconciliation or valuation.

The legacy test adapter links TinyXML2 only to the unit-test executable. CMake uses an exact
installed TinyXML2 11.0.0 package or fetches that pinned version's single-file
parser; the fallback adds no third-party install rules. Bazel pins the same
version and declares the XML files as test runfiles. Ordinary tests run offline
once build dependencies are present. There is no Java/Maven requirement.

Run from the repository root:

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test --build-dir build-strata-cmake \
  --cache off --shared OFF --prefix-path /opt/homebrew --parallel 4 \
  --test-filter FpmlSchedule
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test --batch --output-root /tmp/datetime-fx-bazel \
  --target //Testing/Cxx:DateTimeCxxTests --target //:datetime_consumer_test --jobs 4
```

Original-file SHA-256 checksums:

```text
01a30a214e0c99eb155c00fbce6f45f706b21544e19365667b06ff5b54c80183  ird-ex01-vanilla-swap.xml
e508a9d47091d0fc6e5c6299d08672cb6c1c114d4e49603a5fa1d9616a2c4f0f  ird-ex06-xccy-swap.xml
b13eda5a9d4aba50fafc734046f7eb26a5813c60255b83be37e303d72531e527  ird-ex25-fxnotional-swap.xml
0f34265006ee32c244bc5ccf7279e0c1f7f228c134c36c1e4fcbd5757bacb6f0  official original ird-ex30
f87f3d38780cb478f0435b80baf83f058409a1447434c9f72500504c178ab5f3  normalized ird-ex30-fpml-5-13.xml
```


`TestFpmlDocument.cpp` separately exercises the production libxml2 reader and
embedded 5.13 Recommendation 2 schemas. The unmodified semantic content of
`ird-ex30` is XSD-valid but violates `ird-57` (monthly frequency with NONE roll),
and both legs contain cashflows marked as not matching parameters. The production
reader rejects it; its schedule-generation tests explicitly change the roll to
2 and remove those nonmatching cashflows. This is a test transformation, not a
change to the checked-in example or an assertion that its cashflows reconcile.

The `validation/` directory contains 144 official invalid cases from the same
pinned archive. Every case must pass XSD and fail its named business/reference
rule. Original license comments are retained; only whitespace is normalized.
`validation/manifest.tsv` records the original/normalized SHA-256 and rule ID.
Regenerate with `Scripts/embed_fpml_schemas.py ARCHIVE --negative-tests`.

Fourteen historical cases are excluded: six for removed `ird-12`, five for removed
`shared-12/13/22/27/28`, `invalid-ref-7-01` (its references now have type
CalculationPeriodDatesReference and are checked by ref-8), and
`invalid-ird-2-02`/`invalid-ird-5-02` (their mixed D/W and M frequencies are outside
the current month/year-only conditions of those rules). These exclusions do not
imply that the documents pass every other current rule. Full cross-product,
business-process and coding-scheme conformance is not established by this corpus.
