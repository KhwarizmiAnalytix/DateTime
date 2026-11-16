# Quarisma Date and Util Libraries

![C++17](https://img.shields.io/badge/C++-17-blue.svg?style=flat&logo=c%2B%2B)
![License](https://img.shields.io/badge/license-BSD--3--Clause-green.svg)
![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20macOS-lightgrey.svg)

Date and time manipulation, financial models, and common utilities for quantitative analysis and financial computing, maintained in one repository.

Developed and maintained by [QuarismAnalytix](https://github.com/QuarismAnalytix)

## Features

- Modern C++17 date and time handling
- Optimized for financial calculations
- Cross-platform compatibility
- Integration with Quarisma quantitative analysis ecosystem
- Util calendars, business day conventions, schedules, and holiday generation
- Util pricing models, term structures, and common data containers

## Repository layout

The Date module remains at the repository root. The Util repository is imported
under `Util/`, including its tests and original Git history:

```text
CMakeLists.txt       Date module definition
xsigma.module       QUARISMA::Date metadata
date/               Date implementation
Testing/            Date C++ and Python tests
Util/
  CMakeLists.txt    Util module definition
  xsigma.module     QUARISMA::Util metadata
  date/             Util date implementation and calendar utilities
  common/           Common utilities and identifiers
  model/            Pricing and volatility models
  term_structure/   Term structures
  Testing/          Util C++, Python, and regression tests
```

Both modules retain their existing APIs and Python imports. They contain
different versions of date classes, so their source trees remain separate.
Date's CMake source search is limited to its own `date/` directory; Util sources
are compiled by the Util module definition.

## Building and testing

These are modules of the parent Quarisma build. Their `CMakeLists.txt` files use
the parent's `quarisma_module_*` functions and generated module headers; this
repository does not include that build system or its dependencies. Configuring
this checkout directly with `cmake -S .` is therefore not supported.

Use the parent Quarisma project's module discovery to include both
`xsigma.module` and `Util/xsigma.module`, then build and run the Date and Util
tests through that project. C++ tests are defined in each module's
`Testing/Cxx/CMakeLists.txt`; Python tests also require the built
`quarismamodules` package.

## Dependencies

- Quarisma::Core
- Quarisma::Serialization
- Quarisma::Vectorization
- Quarisma::Math (Util)
- Quarisma::Date (Util)

## Merge history

Util was imported from the local `Util` checkout at commit
`85799a1` using a Git subtree merge without squashing. Date's original history
and Util's original history are both ancestors of the merge commit. The source
repositories are [Date](https://github.com/KhwarizmiAnalytix/Date) and
[Util](https://github.com/KhwarizmiAnalytix/Util).

## License

BSD-3-Clause License

Copyright (c) 2024 QuarismAnalytix

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## Author

**QuarismAnalytix**
- GitHub: [@QuarismAnalytix](https://github.com/QuarismAnalytix)
- Organization: [QuarismAnalytix](https://github.com/QuarismAnalytix)
