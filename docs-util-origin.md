# Datetime Util Library

![C++17](https://img.shields.io/badge/C++-17-blue.svg?style=flat&logo=c%2B%2B)
![License](https://img.shields.io/badge/license-BSD--3--Clause-green.svg)
![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20macOS-lightgrey.svg)

Essential utilities and common functionality for the Datetime quantitative analysis ecosystem.

Developed and maintained by [QuarismAnalytix](https://github.com/QuarismAnalytix)

## Features

- Modern C++17 utility functions
- Common data structures and algorithms
- Error handling and exceptions
- Logging and debugging utilities
- File I/O and serialization helpers
- Cross-platform compatibility
- Integration with Datetime quantitative analysis ecosystem

## Installation

### Using CMake

```cmake
find_package(DatetimeUtil REQUIRED)
target_link_libraries(your_target PRIVATE Datetime::Util)
```

### Building from Source

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

## Dependencies

- Datetime::Core
- Datetime::Serialization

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
