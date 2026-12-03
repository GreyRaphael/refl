#include "refl/refl.hpp"

#include <concepts>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

namespace cfg_test {

struct CustomTag : refl::attr_tag {
  int id;
};

struct SecondaryTag : refl::attr_tag {};

struct StructSchemaTag : refl::attr_tag {
  int version;
};

struct ExcludedWrapper {
  int raw{};
};

template <typename T>
struct is_custom_tag : std::false_type {};

template <>
struct is_custom_tag<CustomTag> : std::true_type {};

class NonAggregateUser {
 public:
  NonAggregateUser() = default;
  NonAggregateUser(int id, std::string name, int secret)
      : id_(id), name_(std::move(name)), secret_(secret) {}

  int id_{};
  std::string name_{};
  int secret_{};
  bool ignored_{true};

  bool operator==(const NonAggregateUser&) const = default;
};

class IntrusiveSample {
 public:
  IntrusiveSample() = default;
  explicit IntrusiveSample(int a, std::string b) : a_(a), b_(std::move(b)) {}

  int a() const { return a_; }
  const std::string& b() const { return b_; }

 private:
  friend struct refl::reflect_access;
  static constexpr std::string_view refl_name() noexcept { return "Sample"; }
  static constexpr auto refl_attrs() noexcept {
    return std::make_tuple(StructSchemaTag{{}, 2});
  }
  static constexpr auto refl_fields() noexcept {
    return std::make_tuple(
        refl::field<&IntrusiveSample::a_>(refl::alias<"alpha">, refl::required),
        refl::field<&IntrusiveSample::b_>(),
        refl::field<&IntrusiveSample::internal_>(refl::skip));
  }

  int a_{0};
  std::string b_{};
  int internal_{999};
};

// Leading and middle skip fields exercise active_to_raw index remapping.
struct MiddleSkip {
  int skip0{};
  int active_a{};
  int skip2{};
  double active_b{};
};

struct AllSkippedConfig {
  int x{};
  int y{};
};

class AllSkippedIntrusive {
 private:
  friend struct refl::reflect_access;
  static constexpr auto refl_fields() noexcept {
    return std::make_tuple(refl::field<&AllSkippedIntrusive::secret_>(refl::skip));
  }
  int secret_{7};
};

struct AggregateWithConfig {
  int first{};
  int hidden{};
  std::string third{};
};

struct NoNameConfig {
  int value{};
};

struct BasePart {
  int base_val{10};
};

struct DerivedPart : BasePart {
  int sub_val{20};
};

struct OtherType {
  int x{};
};

struct MoveOnlyConfigured {
  int id{};
  std::unique_ptr<int> ptr{};
};

struct WithMemberFn {
  int data{};
  int fn() const { return data; }
};

class BadTupleConfig {
 public:
  BadTupleConfig() = default;
  int x{};
};

struct BadStringNameIntrusive {
 private:
  friend struct refl::reflect_access;
  static std::string refl_name() { return "bad"; }
  static constexpr auto refl_fields() noexcept {
    return std::make_tuple(refl::field<&BadStringNameIntrusive::x_>());
  }
  int x_{0};
};

struct BadRvalueFixedNameIntrusive {
 private:
  friend struct refl::reflect_access;
  static constexpr refl::fixed_string<4> refl_name() noexcept { return "bad"; }
  static constexpr auto refl_fields() noexcept {
    return std::make_tuple(refl::field<&BadRvalueFixedNameIntrusive::x_>());
  }
  int x_{0};
};

struct BadStringNameConfig {
  int x{};
};

}  // namespace cfg_test

template <>
inline constexpr bool refl::is_reflect_excluded_v<cfg_test::ExcludedWrapper> =
    true;

template <>
struct refl::meta_config<cfg_test::NonAggregateUser> {
  static constexpr std::string_view name = "User";
  static constexpr auto attrs =
      std::make_tuple(cfg_test::StructSchemaTag{{}, 7});
  static constexpr auto fields = std::make_tuple(
      refl::field<&cfg_test::NonAggregateUser::id_>(
          refl::alias<"user_id">, refl::required, cfg_test::CustomTag{{}, 10}),
      refl::field<&cfg_test::NonAggregateUser::name_>(
          refl::alias<"name">, cfg_test::CustomTag{{}, 20},
          cfg_test::SecondaryTag{}),
      refl::field<&cfg_test::NonAggregateUser::secret_>(
          refl::alias<"secret">),
      refl::field<&cfg_test::NonAggregateUser::ignored_>(refl::skip));
};

template <>
struct refl::meta_config<cfg_test::MiddleSkip> {
  static constexpr auto fields = std::make_tuple(
      refl::field<&cfg_test::MiddleSkip::skip0>(refl::skip),
      refl::field<&cfg_test::MiddleSkip::active_a>(refl::alias<"first">),
      refl::field<&cfg_test::MiddleSkip::skip2>(refl::skip),
      refl::field<&cfg_test::MiddleSkip::active_b>(refl::alias<"second">));
};

template <>
struct refl::meta_config<cfg_test::AllSkippedConfig> {
  static constexpr auto fields = std::make_tuple(
      refl::field<&cfg_test::AllSkippedConfig::x>(refl::skip),
      refl::field<&cfg_test::AllSkippedConfig::y>(refl::skip));
};

template <>
struct refl::meta_config<cfg_test::AggregateWithConfig> {
  static constexpr auto fields = std::make_tuple(
      refl::field<&cfg_test::AggregateWithConfig::first>(refl::alias<"one">),
      refl::field<&cfg_test::AggregateWithConfig::hidden>(refl::skip),
      refl::field<&cfg_test::AggregateWithConfig::third>());
};

template <>
struct refl::meta_config<cfg_test::NoNameConfig> {
  static constexpr auto fields =
      std::make_tuple(refl::field<&cfg_test::NoNameConfig::value>());
};

template <>
struct refl::meta_config<cfg_test::DerivedPart> {
  static constexpr auto fields = std::make_tuple(
      refl::field<&cfg_test::DerivedPart::base_val>(),
      refl::field<&cfg_test::DerivedPart::sub_val>());
};

template <>
struct refl::meta_config<cfg_test::MoveOnlyConfigured> {
  static constexpr auto fields = std::make_tuple(
      refl::field<&cfg_test::MoveOnlyConfigured::id>(),
      refl::field<&cfg_test::MoveOnlyConfigured::ptr>());
};

template <>
struct refl::meta_config<cfg_test::BadTupleConfig> {
  static constexpr auto fields = std::make_tuple(123);
};

template <>
struct refl::meta_config<cfg_test::BadStringNameConfig> {
  inline static const std::string name = "bad";
  static constexpr auto fields =
      std::make_tuple(refl::field<&cfg_test::BadStringNameConfig::x>());
};

TEST_CASE("is_reflect_excluded_v disables reflection") {
  static_assert(!refl::reflectable<cfg_test::ExcludedWrapper>);
}

TEST_CASE("non-aggregate meta_config with alias, skip, required, attrs") {
  static_assert(!std::is_aggregate_v<cfg_test::NonAggregateUser>);
  static_assert(refl::reflectable<cfg_test::NonAggregateUser>);

  using M = refl::meta<cfg_test::NonAggregateUser>;
  static_assert(M::struct_name() == "User");
  static_assert(M::has_struct_attr<cfg_test::StructSchemaTag>);
  static_assert(!M::has_struct_attr<cfg_test::SecondaryTag>);
  static_assert(M::get_struct_attr<cfg_test::StructSchemaTag>().version == 7);
  static_assert(M::count == 3);
  static_assert(M::names[0] == "user_id");
  static_assert(M::names[1] == "name");
  static_assert(M::names[2] == "secret");

  using F0 = M::field_info<0>;
  static_assert(F0::index == 0);
  static_assert(F0::raw_index == 0);
  static_assert(F0::raw_name == "id_");
  static_assert(F0::is_required);
  static_assert(F0::has_attr<cfg_test::CustomTag>);
  static_assert(F0::has_attr_if<cfg_test::is_custom_tag>);
  static_assert(!F0::has_attr<cfg_test::SecondaryTag>);
  static_assert(F0::get_attr<cfg_test::CustomTag>().id == 10);
  static_assert(F0::get_attr_if<cfg_test::is_custom_tag>().id == 10);
  static_assert(refl::is_required_attr<refl::required_t>::value);
  static_assert(!refl::is_required_attr<refl::skip_t>::value);

  using F1 = M::field_info<1>;
  static_assert(!F1::is_required);
  static_assert(F1::has_attr<cfg_test::SecondaryTag>);
  static_assert(F1::get_attr<cfg_test::CustomTag>().id == 20);
  static_assert(refl::index_of<&cfg_test::NonAggregateUser::secret_>() == 2);
  static_assert(
      refl::index_of<cfg_test::NonAggregateUser, "user_id">() == 0);

  cfg_test::NonAggregateUser u{1, "alice", 7};
  const auto& cu = u;
  CHECK(refl::get<"user_id">(cu) == 1);
  CHECK(refl::get<1>(cu) == "alice");

  auto tp = refl::tie_fields(u);
  static_assert(std::tuple_size_v<decltype(tp)> == 3);
  std::get<0>(tp) = 42;
  CHECK(u.id_ == 42);
  CHECK(!refl::dispatch_by_name(u, "ignored_", [](auto&) {}));
}

TEST_CASE("intrusive reflect_access private reflection and struct attrs") {
  static_assert(refl::has_intrusive_meta<cfg_test::IntrusiveSample>);
  static_assert(refl::has_intrusive_attrs<cfg_test::IntrusiveSample>);
  static_assert(refl::reflectable<cfg_test::IntrusiveSample>);

  using M = refl::meta<cfg_test::IntrusiveSample>;
  static_assert(M::struct_name() == "Sample");
  static_assert(M::has_struct_attr<cfg_test::StructSchemaTag>);
  static_assert(M::get_struct_attr<cfg_test::StructSchemaTag>().version == 2);
  static_assert(M::count == 2);
  static_assert(M::names[0] == "alpha");
  static_assert(M::names[1] == "b_");
  static_assert(M::field_info<0>::is_required);

  cfg_test::IntrusiveSample s;
  CHECK(refl::dispatch_by_name(s, "alpha", [](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
      f = 55;
    }
  }));
  CHECK(refl::dispatch_by_name(s, "b_", [](auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, std::string>) {
      f = "priv";
    }
  }));
  CHECK(!refl::dispatch_by_name(s, "internal_", [](auto&) {}));
  CHECK(s.a() == 55);
  CHECK(s.b() == "priv");

  const auto& cs = s;
  CHECK(refl::get<"alpha">(cs) == 55);
  CHECK(refl::get<1>(cs) == "priv");
}

TEST_CASE("leading/middle skip, all-skipped, aggregate meta_config, fallback") {
  using MS = refl::meta<cfg_test::MiddleSkip>;
  static_assert(MS::count == 2);
  static_assert(MS::names[0] == "first");
  static_assert(MS::names[1] == "second");
  static_assert(MS::field_info<0>::index == 0);
  static_assert(MS::field_info<0>::raw_index == 1);
  static_assert(MS::field_info<1>::index == 1);
  static_assert(MS::field_info<1>::raw_index == 3);
  static_assert(std::same_as<MS::field_info<0>::value_type, int>);
  static_assert(std::same_as<MS::field_info<1>::value_type, double>);
  static_assert(refl::index_of<&cfg_test::MiddleSkip::active_a>() == 0);
  static_assert(refl::index_of<&cfg_test::MiddleSkip::active_b>() == 1);
  static_assert(!MS::find_member_index<&cfg_test::MiddleSkip::skip0>().has_value());
  static_assert(!MS::find_member_index<&cfg_test::MiddleSkip::skip2>().has_value());

  cfg_test::MiddleSkip ms{9, 11, 88, 2.5};
  CHECK(refl::get<0>(ms) == 11);
  CHECK(refl::get<1>(ms) == doctest::Approx(2.5));
  CHECK(refl::get<"second">(ms) == doctest::Approx(2.5));

  static_assert(refl::meta<cfg_test::AllSkippedConfig>::count == 0);
  static_assert(refl::meta<cfg_test::AllSkippedConfig>::names.empty());
  static_assert(refl::meta<cfg_test::AllSkippedIntrusive>::count == 0);
  static_assert(refl::meta<cfg_test::AllSkippedIntrusive>::struct_name() ==
                "AllSkippedIntrusive");
  cfg_test::AllSkippedConfig all_skip{};
  CHECK(!refl::dispatch_by_name(all_skip, "x", [](auto&) {}));
  CHECK(!refl::dispatch_by_index(all_skip, 0, [](auto&) {}));

  static_assert(std::is_aggregate_v<cfg_test::AggregateWithConfig>);
  static_assert(refl::meta<cfg_test::AggregateWithConfig>::uses_descriptors);
  static_assert(refl::meta<cfg_test::AggregateWithConfig>::count == 2);
  static_assert(refl::meta<cfg_test::AggregateWithConfig>::names[0] == "one");
  static_assert(refl::meta<cfg_test::AggregateWithConfig>::names[1] == "third");
  static_assert(refl::meta<cfg_test::NoNameConfig>::struct_name() ==
                "NoNameConfig");

  cfg_test::MoveOnlyConfigured moc{7, std::make_unique<int>(99)};
  auto tp = refl::to_tuple(std::move(moc));
  CHECK(std::get<0>(tp) == 7);
  REQUIRE(std::get<1>(tp) != nullptr);
  CHECK(*std::get<1>(tp) == 99);
}

TEST_CASE("member pointer owner matching and negative concept checks") {
  static_assert(
      refl::index_of<cfg_test::DerivedPart, &cfg_test::DerivedPart::base_val>() ==
      0);
  static_assert(
      refl::index_of<cfg_test::DerivedPart, &cfg_test::DerivedPart::sub_val>() ==
      1);
  static_assert(!refl::meta<cfg_test::OtherType>::find_member_index<
                &cfg_test::BasePart::base_val>()
                     .has_value());
  static_assert(!refl::meta<cfg_test::BasePart>::find_member_index<
                &cfg_test::OtherType::x>()
                     .has_value());

  static_assert(![]<typename T>() {
    return requires { refl::field<&T::fn>(); };
  }.template operator()<cfg_test::WithMemberFn>());
  static_assert(![]<auto Ptr>() {
    return requires { refl::field<Ptr>(); };
  }.template operator()<static_cast<int cfg_test::OtherType::*>(nullptr)>());
  static_assert(!refl::has_meta_config<cfg_test::BadTupleConfig>);
  static_assert(!refl::reflectable<cfg_test::BadTupleConfig>);
  static_assert(!refl::has_intrusive_name<cfg_test::BadStringNameIntrusive>);
  static_assert(
      !refl::has_intrusive_name<cfg_test::BadRvalueFixedNameIntrusive>);
  static_assert(!refl::has_meta_config_name<cfg_test::BadStringNameConfig>);

  static_assert(!std::convertible_to<refl::fixed_string<4>, std::string_view>);
  static_assert(
      std::convertible_to<const refl::fixed_string<4>&, std::string_view>);
}
