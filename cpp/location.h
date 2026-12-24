#ifndef LOCATION_OPENLOCATIONCODE_LOCATION_H_
#define LOCATION_OPENLOCATIONCODE_LOCATION_H_

// Positions on the grid that a Plus Code numbers, with libq (C++26). The
// functions of openlocationcode.h take and return doubles; these are exact.

#include <cstddef>
#include <string>

#include <q/id.hpp>
#include <q/units.hpp>
#include <q/units/math.hpp>

namespace openlocationcode {

// The finest cell of a code is 1/25000000 degree high and 1/8192000 wide:
// 1/8000 degree for ten digits, then five digits that divide it into 5 rows
// and 4 columns each. A latitude past a pole is moved into the last cell, a
// longitude past the antimeridian goes around, and a position between two
// cells belongs to the one south and west of it.
using Latitude = q::id<"[-90..90) 1/25000000 [deg] clamp|round_floor">;
using Longitude = q::id<"[-180..180) 1/8192000 [deg] wrap|round_floor">;

// The height and width of a cell, up to 20 degrees.
using CellHeight = q::id<"[0..20] 1/25000000 [deg]">;
using CellWidth = q::id<"[0..20] 1/8192000 [deg]">;

struct Location {
  Latitude latitude;
  Longitude longitude;
};

// The cell of a code: its south-west corner and its size.
struct Cell {
  Location corner;
  CellHeight height;
  CellWidth width;
  std::size_t code_length;
};

std::string Encode(const Location &location, std::size_t code_length);

Cell DecodeCell(const std::string &code);

}  // namespace openlocationcode

#endif  // LOCATION_OPENLOCATIONCODE_LOCATION_H_
