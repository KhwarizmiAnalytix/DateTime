# CI status, 30 December 2026

State at 15:45 UTC of `main` at `3d724c9`,
[run 52749351050](https://github.com/KhwarizmiAnalytix/DateTime/actions/runs/52749351050).

**No job that ran on this commit failed.** The run is not green because seven
jobs never got a machine. `lint` is disabled in the workflow (`if: false`).

| Jobs | Result | Cause |
| --- | --- | --- |
| 14 Linux and Windows jobs, both Excel add-ins included | Passed | |
| 6 macOS jobs | Cancelled, no step ran | GitHub had no macOS arm64 runner for them |
| Desktop Excel / x64 | Queued since 12:27 UTC | No runner has picked it up |

## The real failure, already fixed

[Run 52706366899](https://github.com/KhwarizmiAnalytix/DateTime/actions/runs/52706366899)
(`e046738`) failed in both Excel add-in jobs, at one assertion in
`Testing/Excel/check_tenor_excel.py`. `DT.MARKET_TENOR.MEETING_DATE` had become
available in Excel, but the check's list of expected functions lacked it.
`3d724c9` adds it to the list and tests its results. Both jobs now pass.

## macOS

GitHub's message on each job is "The job was not acquired by Runner of type
hosted even after multiple attempts", with a notice about macOS arm64 capacity.
macOS is therefore **unverified** on `3d724c9`. The last passes were:

| Job | Last pass found |
| --- | --- |
| CMake, shared ON; address sanitizer | `e046738` |
| Bazel, static and shared | `89e1d70` |
| Undefined-behavior sanitizer | `62d1f24` |
| CMake, shared OFF | `5e5cef7` |

Re-run the cancelled jobs once the run has ended. If this keeps happening, use
fewer macOS jobs per push (six now), for example one CMake and one Bazel job,
with the others on a schedule.

## Desktop Excel

The job needs a self-hosted runner labelled `Windows`, `X64` and
`excel-desktop`. None of the 31 desktop jobs in the CI history ever started on
a runner: they were skipped, cancelled or left queued. The runner registrations
could not be read from this session, so whether one exists but is offline is
unknown.

The job is reached only when both Excel add-in jobs pass, so fixing them
exposed it. While it waits, the whole run stays queued, until a runner takes it,
someone cancels it or a new push to `main` replaces it. Either:

- register the runner and keep it online (see [Excel testing](excel-testing.md)); or
- make the job opt-in, for example with a repository variable in its `if:`,
  until a runner exists. The mock-host Excel checks still run on every push.
