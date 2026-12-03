#include "refl/enum_reflect.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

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

enum class EntryConfigured {
  Alpha = 10,
  Beta = 20,
};

enum class EmptyEnum {};

enum class AliasStatus : int {
  Ok = 0,
  Success = 0,
  Fail = 1,
};

enum class AutoAlias : int {
  Primary = 0,
  Secondary = 0,
  Other = 1,
};

enum class U64Flags : std::uint64_t {
  None = 0,
  Read = 1,
  TopBit = std::uint64_t{1} << 63,
};

enum class I64Extremes : std::int64_t {
  Min = std::numeric_limits<std::int64_t>::min(),
  NegOne = -1,
  Zero = 0,
  Max = std::numeric_limits<std::int64_t>::max(),
};

enum class TinyU8 : std::uint8_t {
  Zero = 0,
  Max = 255,
};

enum class Span257Enum : int {
  Start = 0,
  Mid = 128,
  End = 256,
};

enum class NegToPos512 : int {
  NegEdge = -256,
  Center = 0,
  PosEdge = 255,
};

enum class Many16 {
  M00, M01, M02, M03, M04, M05, M06, M07,
  M08, M09, M10, M11, M12, M13, M14, M15,
};

enum class Many260 {
  E000, E001, E002, E003, E004, E005, E006, E007, E008, E009,
  E010, E011, E012, E013, E014, E015, E016, E017, E018, E019,
  E020, E021, E022, E023, E024, E025, E026, E027, E028, E029,
  E030, E031, E032, E033, E034, E035, E036, E037, E038, E039,
  E040, E041, E042, E043, E044, E045, E046, E047, E048, E049,
  E050, E051, E052, E053, E054, E055, E056, E057, E058, E059,
  E060, E061, E062, E063, E064, E065, E066, E067, E068, E069,
  E070, E071, E072, E073, E074, E075, E076, E077, E078, E079,
  E080, E081, E082, E083, E084, E085, E086, E087, E088, E089,
  E090, E091, E092, E093, E094, E095, E096, E097, E098, E099,
  E100, E101, E102, E103, E104, E105, E106, E107, E108, E109,
  E110, E111, E112, E113, E114, E115, E116, E117, E118, E119,
  E120, E121, E122, E123, E124, E125, E126, E127, E128, E129,
  E130, E131, E132, E133, E134, E135, E136, E137, E138, E139,
  E140, E141, E142, E143, E144, E145, E146, E147, E148, E149,
  E150, E151, E152, E153, E154, E155, E156, E157, E158, E159,
  E160, E161, E162, E163, E164, E165, E166, E167, E168, E169,
  E170, E171, E172, E173, E174, E175, E176, E177, E178, E179,
  E180, E181, E182, E183, E184, E185, E186, E187, E188, E189,
  E190, E191, E192, E193, E194, E195, E196, E197, E198, E199,
  E200, E201, E202, E203, E204, E205, E206, E207, E208, E209,
  E210, E211, E212, E213, E214, E215, E216, E217, E218, E219,
  E220, E221, E222, E223, E224, E225, E226, E227, E228, E229,
  E230, E231, E232, E233, E234, E235, E236, E237, E238, E239,
  E240, E241, E242, E243, E244, E245, E246, E247, E248, E249,
  E250, E251, E252, E253, E254, E255, E256, E257, E258, E259,
};

enum class SparseMany {
  S0 = 0,
  S1 = 300,
  S2 = 600,
  S3 = 1200,
};

template <typename T>
struct Holder {
  enum class Nested {
    Alpha = 10,
    Beta = 20,
  };
};

}  // namespace enum_test

namespace {

enum class AnonEnum {
  First = 1,
  Second = 2,
};

}  // namespace

template <>
struct refl::enum_range<enum_test::WideRangeEnum> {
  static constexpr int min = 95;
  static constexpr int max = 105;
};

template <>
struct refl::enum_range<enum_test::TinyU8> {
  static constexpr int min = -20;
  static constexpr int max = 300;
};

template <>
struct refl::enum_range<enum_test::Span257Enum> {
  static constexpr int min = 0;
  static constexpr int max = 256;
};

template <>
struct refl::enum_range<enum_test::Many260> {
  static constexpr int min = 0;
  static constexpr int max = 260;
};

template <>
struct refl::enum_range<enum_test::NegToPos512> {
  static constexpr int min = -256;
  static constexpr int max = 255;
};

template <>
struct refl::enum_range<enum_test::Holder<void()>::Nested> {
  static constexpr int min = 0;
  static constexpr int max = 30;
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

template <>
struct refl::enum_config<enum_test::EntryConfigured> {
  static constexpr std::array entries = {
      refl::enum_entry<enum_test::EntryConfigured>{
          enum_test::EntryConfigured::Alpha, "alpha"},
      refl::enum_entry<enum_test::EntryConfigured>{
          enum_test::EntryConfigured::Beta, "beta"},
  };
};

template <>
struct refl::enum_config<enum_test::U64Flags> {
  static constexpr std::array values = {
      enum_test::U64Flags::None,
      enum_test::U64Flags::Read,
      enum_test::U64Flags::TopBit,
  };
};

template <>
struct refl::enum_config<enum_test::I64Extremes> {
  static constexpr std::array values = {
      enum_test::I64Extremes::Min,
      enum_test::I64Extremes::NegOne,
      enum_test::I64Extremes::Zero,
      enum_test::I64Extremes::Max,
  };
};

template <>
struct refl::enum_config<enum_test::AliasStatus> {
  static constexpr std::array entries = {
      std::pair{enum_test::AliasStatus::Ok, std::string_view{"Ok"}},
      std::pair{enum_test::AliasStatus::Success, std::string_view{"Success"}},
      std::pair{enum_test::AliasStatus::Fail, std::string_view{"Fail"}},
  };
};

template <>
struct refl::enum_config<enum_test::SparseMany> {
  static constexpr std::array values = {
      enum_test::SparseMany::S0,
      enum_test::SparseMany::S1,
      enum_test::SparseMany::S2,
      enum_test::SparseMany::S3,
  };
};

TEST_CASE("automatic scoped, unscoped, negative, and bool enum reflection") {
  static_assert(refl::enum_count<enum_test::Color>() == 3);
  static_assert(refl::enum_to_name(enum_test::Color::Red) == "Red");
  static_assert(refl::enum_to_name(enum_test::Color::Blue) == "Blue");
  static_assert(!refl::enum_to_name(static_cast<enum_test::Color>(99)).has_value());
  static_assert(!refl::enum_to_name(static_cast<enum_test::Color>(-1)).has_value());
  static_assert(refl::name_to_enum<enum_test::Color>("Green") ==
                enum_test::Color::Green);
  static_assert(!refl::name_to_enum<enum_test::Color>("Yellow").has_value());

  static_assert(refl::enum_count<enum_test::SignedOffset>() == 3);
  static_assert(refl::enum_to_name(enum_test::SignedOffset::NegFive) ==
                "NegFive");
  static_assert(!refl::enum_to_name(static_cast<enum_test::SignedOffset>(3))
                     .has_value());
  static_assert(refl::name_to_enum<enum_test::SignedOffset>("Ten") ==
                enum_test::SignedOffset::Ten);

  static_assert(refl::enum_to_name(enum_test::ModeFast) == "ModeFast");
  static_assert(!refl::enum_to_name(static_cast<enum_test::UnscopedMode>(0))
                     .has_value());
  static_assert(refl::name_to_enum<enum_test::UnscopedMode>("ModeSafe") ==
                enum_test::ModeSafe);

  static_assert(refl::enum_count<enum_test::BoolSwitch>() == 2);
  static_assert(refl::enum_to_name(enum_test::BoolSwitch::Off) == "Off");
  static_assert(refl::enum_to_name(enum_test::BoolSwitch::On) == "On");

  static_assert(refl::enum_count<enum_test::EmptyEnum>() == 0);
  static_assert(!refl::enum_to_name(static_cast<enum_test::EmptyEnum>(0))
                     .has_value());
  static_assert(!refl::name_to_enum<enum_test::EmptyEnum>("Anything").has_value());

  CHECK(refl::enum_to_name(enum_test::Color::Green) == "Green");
  CHECK(refl::name_to_enum<enum_test::Color>(std::string("Blue")) ==
        enum_test::Color::Blue);
  CHECK(!refl::name_to_enum<enum_test::Color>(std::string("Purple")).has_value());
  CHECK(!refl::enum_to_name(static_cast<enum_test::Color>(42)).has_value());
}

TEST_CASE("anon, local, template-nested, 64-bit, clamping and alias enums") {
  enum class LocalEnum { Zero = 0, One = 1 };

  // Reference enumerators so Clang instantiates nested template enums.
  constexpr auto nested_alpha = enum_test::Holder<void()>::Nested::Alpha;
  static_assert(refl::enum_to_name(nested_alpha) == "Alpha");
  static_assert(
      refl::name_to_enum<enum_test::Holder<void()>::Nested>("Beta") ==
      enum_test::Holder<void()>::Nested::Beta);
  static_assert(refl::enum_count<enum_test::Holder<void()>::Nested>() == 2);

  static_assert(refl::enum_to_name(AnonEnum::First) == "First");
  static_assert(refl::name_to_enum<AnonEnum>("Second") == AnonEnum::Second);
  static_assert(refl::enum_to_name(LocalEnum::Zero) == "Zero");
  static_assert(refl::name_to_enum<LocalEnum>("One") == LocalEnum::One);

  static_assert(refl::enum_to_name(enum_test::U64Flags::None) == "None");
  static_assert(refl::enum_to_name(enum_test::U64Flags::TopBit) == "TopBit");
  static_assert(refl::name_to_enum<enum_test::U64Flags>("TopBit") ==
                enum_test::U64Flags::TopBit);
  static_assert(!refl::enum_to_name(static_cast<enum_test::U64Flags>(99))
                     .has_value());

  static_assert(refl::enum_to_name(enum_test::I64Extremes::Min) == "Min");
  static_assert(refl::enum_to_name(enum_test::I64Extremes::Max) == "Max");
  static_assert(refl::name_to_enum<enum_test::I64Extremes>("NegOne") ==
                enum_test::I64Extremes::NegOne);
  CHECK(refl::enum_to_name(enum_test::I64Extremes::Min) == "Min");
  CHECK(refl::name_to_enum<enum_test::U64Flags>(std::string("TopBit")) ==
        enum_test::U64Flags::TopBit);

  // Underlying uint8_t clamping across [-20, 300] -> [0, 255].
  static_assert(refl::enum_count<enum_test::TinyU8>() == 2);
  static_assert(refl::enum_to_name(enum_test::TinyU8::Zero) == "Zero");
  static_assert(refl::enum_to_name(enum_test::TinyU8::Max) == "Max");
  static_assert(refl::name_to_enum<enum_test::TinyU8>("Max") ==
                enum_test::TinyU8::Max);

  // Alias enumerators: primary name preserved, both names resolve, all visited.
  static_assert(refl::enum_count<enum_test::AliasStatus>() == 3);
  static_assert(refl::enum_to_name(enum_test::AliasStatus::Ok) == "Ok");
  static_assert(refl::enum_to_name(enum_test::AliasStatus::Success) == "Ok");
  static_assert(refl::name_to_enum<enum_test::AliasStatus>("Success") ==
                enum_test::AliasStatus::Ok);
  static_assert(refl::name_to_enum<enum_test::AliasStatus>("Ok") ==
                enum_test::AliasStatus::Ok);
  static_assert(refl::name_to_enum<enum_test::AliasStatus>("Fail") ==
                enum_test::AliasStatus::Fail);

  static_assert(refl::enum_count<enum_test::AutoAlias>() == 2);
  static_assert(refl::enum_to_name(enum_test::AutoAlias::Primary) ==
                refl::enum_to_name(enum_test::AutoAlias::Secondary));
  static_assert(refl::enum_to_name(enum_test::AutoAlias::Other) == "Other");

  std::string alias_joined;
  refl::for_each_enum<enum_test::AliasStatus>(
      [&](enum_test::AliasStatus, std::string_view name) {
        alias_joined.append(name).push_back(':');
      });
  CHECK(alias_joined == "Ok:Success:Fail:");
}

TEST_CASE("chunked wide scan (span 257 & 512), hash >12, sparse, and visitors") {
  static_assert(refl::enum_count<enum_test::Span257Enum>() == 3);
  static_assert(refl::enum_to_name(enum_test::Span257Enum::Start) == "Start");
  static_assert(refl::enum_to_name(enum_test::Span257Enum::End) == "End");
  static_assert(refl::name_to_enum<enum_test::Span257Enum>("Mid") ==
                enum_test::Span257Enum::Mid);

  static_assert(refl::enum_count<enum_test::NegToPos512>() == 3);
  static_assert(refl::enum_to_name(enum_test::NegToPos512::NegEdge) ==
                "NegEdge");
  static_assert(refl::enum_to_name(enum_test::NegToPos512::PosEdge) ==
                "PosEdge");

  static_assert(refl::enum_count<enum_test::Many16>() == 16);
  static_assert(refl::enum_to_name(enum_test::Many16::M15) == "M15");
  static_assert(refl::name_to_enum<enum_test::Many16>("M09") ==
                enum_test::Many16::M09);
  CHECK(refl::name_to_enum<enum_test::Many16>(std::string("M12")) ==
        enum_test::Many16::M12);
  CHECK(!refl::name_to_enum<enum_test::Many16>(std::string("M99")).has_value());

  static_assert(refl::enum_count<enum_test::Many260>() == 260);
  static_assert(refl::enum_to_name(enum_test::Many260::E000) == "E000");
  static_assert(refl::enum_to_name(enum_test::Many260::E259) == "E259");
  static_assert(refl::name_to_enum<enum_test::Many260>("E200") ==
                enum_test::Many260::E200);
  CHECK(refl::enum_to_name(enum_test::Many260::E128) == "E128");
  CHECK(refl::name_to_enum<enum_test::Many260>(std::string("E259")) ==
        enum_test::Many260::E259);

  static_assert(refl::enum_to_name(enum_test::SparseMany::S3) == "S3");
  static_assert(!refl::enum_to_name(static_cast<enum_test::SparseMany>(500))
                     .has_value());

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
  CHECK(!refl::enum_to_name(static_cast<enum_test::CustomNamed>(99))
             .has_value());
  CHECK(!refl::name_to_enum<enum_test::CustomNamed>(std::string("Low"))
             .has_value());

  static_assert(refl::enum_count<enum_test::EntryConfigured>() == 2);
  static_assert(refl::enum_to_name(enum_test::EntryConfigured::Alpha) ==
                "alpha");
  static_assert(refl::name_to_enum<enum_test::EntryConfigured>("beta") ==
                enum_test::EntryConfigured::Beta);
  std::string ec_joined;
  refl::for_each_enum<enum_test::EntryConfigured>(
      [&](enum_test::EntryConfigured, std::string_view name) {
        ec_joined.append(name).push_back(',');
      });
  CHECK(ec_joined == "alpha,beta,");

  constexpr auto vals = refl::enum_values<enum_test::Color>();
  constexpr auto names = refl::enum_names<enum_test::Color>();
  static_assert(vals[1] == enum_test::Color::Green);
  static_assert(names[2] == "Blue");
  static_assert(refl::enum_entries<enum_test::Color>().size() == 3);

  std::string joined;
  refl::for_each_enum<enum_test::Color>(
      [&](enum_test::Color, std::string_view name, std::size_t idx) {
        joined.append(name).push_back(':');
        CHECK(idx < 3);
      });
  CHECK(joined == "Red:Green:Blue:");

  std::string entry_names;
  refl::for_each_enum<enum_test::Color>(
      [&](const refl::enum_entry<enum_test::Color>& e) {
        entry_names.append(e.name).push_back(',');
      });
  CHECK(entry_names == "Red,Green,Blue,");

  std::size_t seen = 0;
  bool completed =
      refl::for_each_enum<enum_test::Color>([&](enum_test::Color c) {
        ++seen;
        return c != enum_test::Color::Green;
      });
  CHECK(!completed);
  CHECK(seen == 2);

  bool all_ok =
      refl::for_each_enum<enum_test::Color>([](enum_test::Color) { return true; });
  CHECK(all_ok);

  // EmptyEnum with generic lambda and DefaultRet = bool.
  std::size_t empty_calls = 0;
  refl::for_each_enum<enum_test::EmptyEnum>(
      [&](auto&&) { ++empty_calls; });
  CHECK(empty_calls == 0);
  CHECK(refl::for_each_enum<enum_test::EmptyEnum, bool>(
      [](auto&&) { return false; }));
  CHECK(refl::for_each_enum<enum_test::EmptyEnum>(
      [](enum_test::EmptyEnum) -> bool { return false; }));
}
