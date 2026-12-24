// The typed interface of location.h: every row of the test data, read as the
// decimal it is, with no tolerance.
#include "location.h"

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "gtest/gtest.h"
#include "openlocationcode.h"
#include <q/id/io.hpp>

namespace openlocationcode {
namespace {

using q::operator""_q;
using q::si::degree;

std::vector<std::vector<std::string>> read_csv(const std::string &path) {
  std::vector<std::vector<std::string>> rows;
  std::ifstream file(path);
  for (std::string line; std::getline(file, line);) {
    if (line.empty() || line[0] == '#') continue;
    std::stringstream cells(line);
    std::vector<std::string> &row = rows.emplace_back();
    for (std::string cell; std::getline(cells, cell, ',');) row.push_back(cell);
  }
  EXPECT_FALSE(rows.empty());
  return rows;
}

// A decimal of the test data, in degrees: up to 20 decimals.
using Decimal = q::id<"[-1'000'000..1'000'000] 1e-20 [deg]">;
Decimal decimal(const std::string &text) {
  return Decimal{q::parse<Decimal::rep>(text).value(), degree};
}

TEST(LocationTest, EncodesEveryPositionOfTheTestData) {
  for (const auto &row : read_csv("test_data/encoding.csv")) {
    const Location location{Latitude{decimal(row[0])}, Longitude{decimal(row[1])}};
    EXPECT_EQ(Encode(location, std::stoul(row[4])), row[5]) << row[0] << ", " << row[1];
    EXPECT_EQ(location.latitude.step().to<long>(), std::stol(row[2]));
    // (The data has a longitude of 180 once as 360 degrees of steps.)
    EXPECT_EQ(location.longitude.step().to<long>(), std::stol(row[3]) % 2949120000);
  }
}

TEST(LocationTest, DecodesEveryCodeOfTheTestData) {
  // The data gives the corners to about ten decimals.
  const auto near = [](const auto &exact, const std::string &text) {
    return q::math::abs(exact - decimal(text)) <= 1e-10_q * degree;
  };
  for (const auto &row : read_csv("test_data/decoding.csv")) {
    const Cell cell = DecodeCell(row[0]);
    const auto &[latitude, longitude] = cell.corner;
    EXPECT_EQ(cell.code_length, std::stoul(row[1]));
    EXPECT_TRUE(near(latitude, row[2])) << row[0];
    EXPECT_TRUE(near(longitude, row[3])) << row[0];
    EXPECT_TRUE(near(latitude + cell.height, row[4])) << row[0];
    EXPECT_TRUE(near(longitude + cell.width, row[5])) << row[0];
    // The corner of a cell encodes to the cell's code.
    if (cell.code_length >= 10) {
      // (One code of the data is longer than the 15 digits that count.)
      EXPECT_EQ(Encode(cell.corner, cell.code_length),
                row[0].substr(0, cell.code_length + 1));
    }
  }
}

TEST(LocationTest, EveryDoubleHasACode) {
  for (double degrees : {0.0 / 0.0, 1 / 0.0, -1 / 0.0, 1e300, -1e300, 5e-324}) {
    EXPECT_TRUE(IsFull(Encode({degrees, degrees}))) << degrees;
  }
}

}  // namespace
}  // namespace openlocationcode
