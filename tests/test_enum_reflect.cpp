#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdint>
#include <string>
#include <string_view>

#include "refl/enum_reflect.hpp"

namespace enum_test {

enum class Color { Red = 0, Green = 1, Blue = 2 };

enum class SignedOffset : int {
  NegFive = -5,
  Zero = 0,
  Ten = 10,
};

enum UnscopedMode {
  ModeFast = 1,
  ModeSafe = 2,
};

enum class BoolSwitch : bool {
  Off = false,
  On = true,
};

enum class WideRangeEnum : int {
  Low = 100,
  High = 102,
};

enum class SparseStatus : int {
  Ok = 200,
  NotFound = 404,
  ServerError = 500,
};

enum class CustomNamed {
  Low = 1,
  High = 2,
};

enum class EmptyEnum {};

}  // namespace enum_test

template <>
struct refl::enum_range<enum_test::WideRangeEnum> {
  static constexpr int min = 95;
  static constexpr int max = 105;
};

template <>
struct refl::enum_config<enum_test::SparseStatus> {
  static constexpr std::array values = {
      enum_test::SparseStatus::Ok,
      enum_test::SparseStatus::NotFound,
      enum_test::SparseStatus::ServerError,
  };
};

template <>
struct refl::enum_config<enum_test::CustomNamed> {
  static constexpr std::array entries = {
      std::pair{enum_test::CustomNamed::Low, std::string_view{"LOW"}},
      std::pair{enum_test::CustomNamed::High, std::string_view{"HIGH"}},
  };
};

TEST_CASE("automatic scoped, unscoped, negative, and bool enum reflection") {
  static_assert(refl::enum_count<enum_test::Color>() == 3);
  static_assert(refl::enum_to_name(enum_test::Color::Red) == "Red");
  static_assert(refl::enum_to_name(enum_test::Color::Blue) == "Blue");
  static_assert(refl::name_to_enum<enum_test::Color>("Green") ==
                enum_test::Color::Green);
  static_assert(!refl::name_to_enum<enum_test::Color>("Yellow").has_value());

  static_assert(refl::enum_count<enum_test::SignedOffset>() == 3);
  static_assert(refl::enum_to_name(enum_test::SignedOffset::NegFive) ==
                "NegFive");
  static_assert(refl::name_to_enum<enum_test::SignedOffset>("Ten") ==
                enum_test::SignedOffset::Ten);

  static_assert(refl::enum_to_name(enum_test::ModeFast) == "ModeFast");
  static_assert(refl::name_to_enum<enum_test::UnscopedMode>("ModeSafe") ==
                enum_test::ModeSafe);

  static_assert(refl::enum_count<enum_test::BoolSwitch>() == 2);
  static_assert(refl::enum_to_name(enum_test::BoolSwitch::Off) == "Off");
  static_assert(refl::enum_to_name(enum_test::BoolSwitch::On) == "On");

  static_assert(refl::enum_count<enum_test::EmptyEnum>() == 0);
  static_assert(!refl::enum_to_name(static_cast<enum_test::EmptyEnum>(0))
                     .has_value());

  CHECK(refl::enum_to_name(enum_test::Color::Green) == "Green");
}

TEST_CASE("enum_range, sparse values, custom entries, and iteration") {
  static_assert(refl::enum_to_name(enum_test::WideRangeEnum::Low) == "Low");
  static_assert(refl::name_to_enum<enum_test::WideRangeEnum>("High") ==
                enum_test::WideRangeEnum::High);

  static_assert(refl::enum_to_name(enum_test::SparseStatus::NotFound) ==
                "NotFound");
  static_assert(refl::name_to_enum<enum_test::SparseStatus>("ServerError") ==
                enum_test::SparseStatus::ServerError);
  CHECK(!refl::enum_to_name(static_cast<enum_test::SparseStatus>(999))
             .has_value());

  static_assert(refl::enum_to_name(enum_test::CustomNamed::Low) == "LOW");
  static_assert(refl::name_to_enum<enum_test::CustomNamed>("HIGH") ==
                enum_test::CustomNamed::High);

  constexpr auto vals = refl::enum_values<enum_test::Color>();
  constexpr auto names = refl::enum_names<enum_test::Color>();
  static_assert(vals[1] == enum_test::Color::Green);
  static_assert(names[2] == "Blue");
  static_assert(refl::enum_entries<enum_test::Color>().size() == 3);

  std::string joined;
  refl::for_each_enum<enum_test::Color>(
      [&](enum_test::Color, std::string_view name, size_t idx) {
        joined.append(name).push_back(':');
        CHECK(idx < 3);
      });
  CHECK(joined == "Red:Green:Blue:");

  size_t seen = 0;
  bool completed =
      refl::for_each_enum<enum_test::Color>([&](enum_test::Color c) {
        ++seen;
        return c != enum_test::Color::Green;
      });
  CHECK(!completed);
  CHECK(seen == 2);
}
