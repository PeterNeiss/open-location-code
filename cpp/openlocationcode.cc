#include "openlocationcode.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

#include "codearea.h"
#include "location.h"

namespace openlocationcode {
namespace internal {
const char kSeparator = '+';
const char kPaddingCharacter = '0';
const char kAlphabet[] = "23456789CFGHJMPQRVWX";
// Number of digits in the alphabet.
const size_t kEncodingBase = 20;
// The max number of digits returned in a Plus Code. Roughly 1 x 0.5 cm.
const size_t kMaximumDigitCount = 15;
const size_t kMinimumDigitCount = 2;
const size_t kPairCodeLength = 10;
const size_t kGridCodeLength = kMaximumDigitCount - kPairCodeLength;
const size_t kGridColumns = 4;
const size_t kGridRows = kEncodingBase / kGridColumns;
const size_t kSeparatorPosition = 8;
// Work out the encoding base exponent necessary to represent 360 degrees.
const size_t kInitialExponent = 1;
// Work out the enclosing resolution (in degrees) for the grid algorithm.
const double kGridSizeDegrees = 1 / 8000.0;
// Lookup table of the alphabet positions of characters 'C' through 'X',
// inclusive. A value of -1 means the character isn't part of the alphabet.
const int kPositionLUT['X' - 'C' + 1] = {8,  -1, -1, 9,  10, 11, -1, 12,
                                         -1, -1, 13, -1, -1, 14, 15, 16,
                                         -1, -1, -1, 17, 18, 19};

namespace {

using q::operator""_q;
using q::si::degree;

// A double stands for the decimal it was written as: 13 decimals, 10 nm, which
// every double up to 180 holds.
using FineLatitude = q::id<"[-90..90] 1e-13 [deg] clamp|round_half_away">;
using FineLongitude = q::id<"[-180..180) 1e-13 [deg] wrap|round_half_away">;

// (A NaN counts as 0.)
FineLatitude fine_latitude(double degrees) {
  return FineLatitude::try_make(degrees, degree).value_or(FineLatitude{});
}
FineLongitude fine_longitude(double degrees) {
  return FineLongitude::try_make(degrees, degree).value_or(FineLongitude{});
}
Location to_location(const LatLng &location) {
  return {Latitude{fine_latitude(location.latitude)},
          Longitude{fine_longitude(location.longitude)}};
}

// The number of cells from the south pole, and from the antimeridian.
using LatitudeStep = q::step_t<Latitude>;
using LongitudeStep = q::step_t<Longitude>;

using Digit = q::id<"[0..19]">;

// The height and width of the cell that 2, 4, 6, 8 and 10 digits leave.
using PairSize = q::id<"[0..20] 1/8000 [deg]">;
constexpr std::array<PairSize, 5> kPairSizes{
    20_q * degree, 1_q * degree, 0.05_q * degree, 0.0025_q * degree,
    0.000125_q * degree};
// And 11 to 15 digits.
constexpr std::array<CellHeight, 5> kRowHeights{
    "1/40000"_q * degree, "1/200000"_q * degree, "1/1000000"_q * degree,
    "1/5000000"_q * degree, "1/25000000"_q * degree};
constexpr std::array<CellWidth, 5> kColumnWidths{
    "1/32000"_q * degree, "1/128000"_q * degree, "1/512000"_q * degree,
    "1/2048000"_q * degree, "1/8192000"_q * degree};

std::string encode_steps(LatitudeStep lat, LongitudeStep lng,
                         size_t code_length) {
  // Reserve characters for the code digits and the separator.
  std::string code = "1234567890abcdef";
  // Add the separator character.
  code[kSeparatorPosition] = kSeparator;

  // Compute the grid part of the code: five digits, the last one first.
  if (code_length > kPairCodeLength) {
    for (size_t i = kGridCodeLength; i >= 1; i--) {
      const auto [south, row] = divmod(lat, 5_q);
      const auto [west, column] = divmod(lng, 4_q);
      code[kSeparatorPosition + 2 + i] = kAlphabet[row * 4_q + column];
      lat = south;
      lng = west;
    }
  } else {
    lat = div(lat, 3125_q, q::round_floor);  // 5 rows, five times
    lng = div(lng, 1024_q, q::round_floor);  // 4 columns
  }
  // Then the pairs, the last one after the separator.
  for (size_t position : {9, 6, 4, 2, 0}) {
    const auto [south, lat_digit] = divmod(lat, 20_q);
    const auto [west, lng_digit] = divmod(lng, 20_q);
    code[position] = kAlphabet[lat_digit];
    code[position + 1] = kAlphabet[lng_digit];
    lat = south;
    lng = west;
  }
  // Replace digits with padding if necessary.
  if (code_length < kSeparatorPosition) {
    for (size_t i = code_length; i < kSeparatorPosition; i++) {
      code[i] = kPaddingCharacter;
    }
    code_length = kSeparatorPosition;
  }
  // Return the code up to and including the separator.
  return code.substr(0, code_length + 1);
}

}  // namespace

int64_t latitudeToInteger(double latitude) {
  return Latitude{fine_latitude(latitude)}.step().to<int64_t>();
}

int64_t longitudeToInteger(double longitude) {
  return Longitude{fine_longitude(longitude)}.step().to<int64_t>();
}

std::string encodeIntegers(int64_t lat_val, int64_t lng_val,
                           size_t code_length) {
  return encode_steps(LatitudeStep{lat_val, q::clamp},
                      LongitudeStep{lng_val, q::wrap}, code_length);
}
}  // namespace internal

namespace {

using internal::kPairSizes;
using q::operator""_q;
using q::si::degree;

// Returns the position of a char in the encoding alphabet, if it is in it.
std::optional<internal::Digit> get_alphabet_position(char c) {
  // We use a lookup table for performance reasons (e.g. over std::find).
  int position = -1;
  if (c >= 'C' && c <= 'X') position = internal::kPositionLUT[c - 'C'];
  if (c >= 'c' && c <= 'x') position = internal::kPositionLUT[c - 'c'];
  if (c >= '2' && c <= '9') position = c - '2';
  if (const auto digit = internal::Digit::try_make(position)) return *digit;
  return std::nullopt;
}

// Remove the separator and padding characters from the code.
std::string clean_code_chars(const std::string &code) {
  std::string clean_code(code);
  clean_code.erase(
      std::remove(clean_code.begin(), clean_code.end(), internal::kSeparator),
      clean_code.end());
  if (clean_code.find(internal::kPaddingCharacter)) {
    clean_code =
        clean_code.substr(0, clean_code.find(internal::kPaddingCharacter));
  }
  return clean_code;
}

}  // anonymous namespace

std::string Encode(const Location &location, size_t code_length) {
  // Limit the maximum number of digits in the code.
  code_length = std::min(code_length, internal::kMaximumDigitCount);
  // Ensure the length is valid.
  code_length = std::max(code_length, internal::kMinimumDigitCount);
  if (code_length < internal::kPairCodeLength && code_length % 2 == 1) {
    code_length = code_length + 1;
  }
  return internal::encode_steps(location.latitude.step(),
                                location.longitude.step(), code_length);
}

std::string Encode(const LatLng &location, size_t code_length) {
  return Encode(internal::to_location(location), code_length);
}

std::string Encode(const LatLng &location) {
  return Encode(location, internal::kPairCodeLength);
}

Cell DecodeCell(const std::string &code) {
  std::string clean_code = clean_code_chars(code);
  // Constrain to the maximum length.
  if (clean_code.size() > internal::kMaximumDigitCount) {
    clean_code = clean_code.substr(0, internal::kMaximumDigitCount);
  }
  const size_t digits = clean_code.size();
  // (A character outside the alphabet counts as 0, and an invalid code past
  // the north pole ends there.)
  const auto digit = [&](size_t i) {
    return get_alphabet_position(clean_code[i]).value_or(0_q);
  };
  Cell cell{{-90_q * degree, -180_q * degree}, 20_q * degree, 20_q * degree,
            digits};
  Latitude &lat = cell.corner.latitude;
  Longitude &lng = cell.corner.longitude;
  for (size_t i = 0; i + 1 < std::min(digits, internal::kPairCodeLength);
       i += 2) {
    const auto size = kPairSizes[i / 2];
    lat += digit(i) * size;
    lng += digit(i + 1) * size;
    cell.height = size;
    cell.width = size;
  }
  for (size_t i = internal::kPairCodeLength; i < digits; i++) {
    const auto [row, column] = divmod(digit(i), 4_q);
    cell.height = internal::kRowHeights[i - internal::kPairCodeLength];
    cell.width = internal::kColumnWidths[i - internal::kPairCodeLength];
    lat += row * cell.height;
    lng += column * cell.width;
  }
  return cell;
}

CodeArea Decode(const std::string &code) {
  const Cell cell = DecodeCell(code);
  const auto degrees = [](auto angle) {
    return angle.numerical_value_in(degree).template to<double>();
  };
  const auto &[lat, lng] = cell.corner;
  return CodeArea(degrees(lat), degrees(lng), degrees(lat + cell.height),
                  degrees(lng + cell.width), cell.code_length);
}

std::string Shorten(const std::string &code, const LatLng &reference_location) {
  if (!IsFull(code)) {
    return code;
  }
  if (code.find(internal::kPaddingCharacter) != std::string::npos) {
    return code;
  }
  const Cell cell = DecodeCell(code);
  // How close are the latitude and longitude to the code center.
  const auto range =
      max(q::math::abs(cell.corner.latitude + cell.height / 2_q -
              internal::fine_latitude(reference_location.latitude)),
          q::math::abs(cell.corner.longitude + cell.width / 2_q -
              internal::fine_longitude(reference_location.longitude)));
  for (size_t removal_length : {8, 6, 4}) {
    // Check if we're close enough to shorten. The range must be less than 1/2
    // the resolution to shorten at all, and we want to allow some safety, so
    // use 0.3 instead of 0.5 as a multiplier.
    if (range < kPairSizes[removal_length / 2 - 1] * 0.3_q) {
      return code.substr(removal_length);
    }
  }
  return code;
}

std::string RecoverNearest(const std::string &short_code,
                           const LatLng &reference_location) {
  if (!IsShort(short_code)) {
    std::string code = short_code;
    std::transform(code.begin(), code.end(), code.begin(), ::toupper);
    return code;
  }
  const auto latitude = internal::fine_latitude(reference_location.latitude);
  const auto longitude = internal::fine_longitude(reference_location.longitude);
  // Compute the number of digits we need to recover.
  const size_t padding_length =
      internal::kSeparatorPosition - short_code.find(internal::kSeparator);
  // The resolution (height and width) of the padded area.
  const auto resolution = kPairSizes[padding_length / 2 - 1];
  const auto half_res = resolution / 2_q;
  // Use the reference location to pad the supplied short code and decode it.
  const std::string padding_code = Encode(reference_location);
  const Cell cell =
      DecodeCell(padding_code.substr(0, padding_length) + short_code);
  // How many degrees latitude is the code from the reference? If it is more
  // than half the resolution, we need to move it north or south but keep it
  // within -90 to 90 degrees.
  const auto center_lat = cell.corner.latitude + cell.height / 2_q;
  const auto center_lng = cell.corner.longitude + cell.width / 2_q;
  Location nearest{Latitude{center_lat}, Longitude{center_lng}};
  if (latitude + half_res < center_lat &&
      center_lat - resolution > -90_q * degree) {
    // If the proposed code is more than half a cell north of the reference
    // location, it's too far, and the best match will be one cell south.
    nearest.latitude = center_lat - resolution;
  } else if (latitude - half_res > center_lat &&
             center_lat + resolution < 90_q * degree) {
    // If the proposed code is more than half a cell south of the reference
    // location, it's too far, and the best match will be one cell north.
    nearest.latitude = center_lat + resolution;
  }
  // How many degrees longitude is the code from the reference?
  if (longitude + half_res < center_lng) {
    nearest.longitude = center_lng - resolution;
  } else if (longitude - half_res > center_lng) {
    nearest.longitude = center_lng + resolution;
  }
  return Encode(nearest, CodeLength(short_code) + padding_length);
}

bool IsValid(const std::string &code) {
  if (code.empty()) {
    return false;
  }
  size_t separatorPos = code.find(internal::kSeparator);
  // The separator is required.
  if (separatorPos == std::string::npos) {
    return false;
  }
  // There must only be one separator.
  if (code.find_first_of(internal::kSeparator) !=
      code.find_last_of(internal::kSeparator)) {
    return false;
  }
  // Is the separator the only character?
  if (code.length() == 1) {
    return false;
  }
  // Is the separator in an illegal position?
  if (separatorPos > internal::kSeparatorPosition || separatorPos % 2 == 1) {
    return false;
  }
  // We can have an even number of padding characters before the separator,
  // but then it must be the final character.
  std::size_t paddingStart = code.find_first_of(internal::kPaddingCharacter);
  if (paddingStart != std::string::npos) {
    // Short codes cannot have padding
    if (separatorPos < internal::kSeparatorPosition) {
      return false;
    }
    // The first padding character needs to be in an odd position.
    if (paddingStart == 0 || paddingStart % 2) {
      return false;
    }
    // Padded codes must not have anything after the separator
    if (code.size() > separatorPos + 1) {
      return false;
    }
    // Get from the first padding character to the separator
    std::string paddingSection =
        code.substr(paddingStart, internal::kSeparatorPosition - paddingStart);
    paddingSection.erase(
        std::remove(paddingSection.begin(), paddingSection.end(),
                    internal::kPaddingCharacter),
        paddingSection.end());
    // After removing padding characters, we mustn't have anything left.
    if (!paddingSection.empty()) {
      return false;
    }
  }
  // If there are characters after the separator, make sure there isn't just
  // one of them (not legal).
  if (code.size() - code.find(internal::kSeparator) - 1 == 1) {
    return false;
  }
  // Are there any invalid characters?
  for (char c : code) {
    if (c != internal::kSeparator && c != internal::kPaddingCharacter &&
        !get_alphabet_position(c)) {
      return false;
    }
  }
  return true;
}

bool IsShort(const std::string &code) {
  // Check it's valid.
  if (!IsValid(code)) {
    return false;
  }
  // If there are less characters than expected before the SEPARATOR.
  if (code.find(internal::kSeparator) < internal::kSeparatorPosition) {
    return true;
  }
  return false;
}

bool IsFull(const std::string &code) {
  if (!IsValid(code)) {
    return false;
  }
  // If it's short, it's not full.
  if (IsShort(code)) {
    return false;
  }
  // The code must not decode to a latitude of 90 degrees or more.
  const auto first_latitude = get_alphabet_position(code.at(0));
  if (first_latitude && *first_latitude * 20_q >= 180) {
    return false;
  }
  // Nor to a longitude of 180 degrees or more.
  const auto first_longitude = get_alphabet_position(code.at(1));
  if (first_longitude && *first_longitude * 20_q >= 360) {
    return false;
  }
  return true;
}

size_t CodeLength(const std::string &code) {
  std::string clean_code = clean_code_chars(code);
  return clean_code.size();
}

}  // namespace openlocationcode
