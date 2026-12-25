# The C++ library on libq

The branch `libq` of this fork replaces the arithmetic of `openlocationcode.cc`
with [libq](https://github.com/PeterNeiss/libq), a C++26 library for numbers
whose range and step size are part of the type. It is an experiment and not
connected with the Open Location Code project. The public functions and their
tests are unchanged.

```cpp
using Latitude  = q::id<"[-90..90) 1/25000000 [deg] clamp|round_floor">;
using Longitude = q::id<"[-180..180) 1/8192000 [deg] wrap|round_floor">;
```

The two types hold what the integer code did by hand: a latitude past a pole
ends in the last cell, a longitude past the antimeridian goes around, and every
position belongs to the cell south and west of it. [`location.h`](location.h)
offers them as an interface of its own, `Encode(Location)` and `DecodeCell`,
which is exact.

## Results

| | original | on libq |
|---|---|---|
| wrong codes for the 302 rows of `encoding.csv`, given as `double` | 13 (the test allows 5 %) | 0 |
| codes that differ from exact arithmetic, 3 million random positions | 41 096 | 0 |
| encode, 10 digits | 20 ns each | 22 ns each |
| decode, 11 digits | 69 ns each | 66 ns each |
| shorten | 195 ns each | 150 ns each |
| recover the nearest | 186 ns each | 141 ns each |

- A `double` stands for the decimal it was written as, to 13 places (10 nm).
  The original multiplies the `double` and takes the floor, which lands one
  cell off where the product falls just below a whole number: 41.3, −19.1.
- Encoding is slower by that fix alone: the original with the same rounding takes as
  long.
- `RecoverNearest` with a reference past a pole returns the nearest code. The
  original moves the reference by half a cell of the short code's own length,
  so it can return a cell farther south.
- The differences were judged in exact rational arithmetic in Python.

## Build

GCC 16 and CMake 3.30, and a libq newer than 0.15.0 (`CMakeLists.txt` names the
commit):

```bash
cmake -B build -S cpp -DCMAKE_CXX_COMPILER=g++-16 -DCMAKE_CXX_STANDARD=26 -DCMAKE_BUILD_TYPE=Release
cmake --build build && ctest --test-dir build
```
