#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <string>
#include <tuple>

#include "refl/meta.hpp"

namespace cfg_test {

struct CustomTag : refl::attr_tag {
  int id;
};

struct SecondaryTag : refl::attr_tag {};

struct ExcludedWrapper {
  int raw{};
};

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

}  // namespace cfg_test

template <>
inline constexpr bool refl::is_reflect_excluded_v<cfg_test::ExcludedWrapper> =
    true;

template <>
struct refl::meta_config<cfg_test::NonAggregateUser> {
  static constexpr std::string_view name = "User";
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

TEST_CASE("is_reflect_excluded_v disables reflection") {
  static_assert(!refl::reflectable<cfg_test::ExcludedWrapper>);
}

TEST_CASE("non-aggregate meta_config with alias, skip, required, custom attrs") {
  static_assert(!std::is_aggregate_v<cfg_test::NonAggregateUser>);
  static_assert(refl::reflectable<cfg_test::NonAggregateUser>);

  using M = refl::meta<cfg_test::NonAggregateUser>;
  static_assert(M::struct_name() == "User");
  static_assert(M::count == 3);
  static_assert(M::names[0] == "user_id");
  static_assert(M::names[1] == "name");
  static_assert(M::names[2] == "secret");

  using F0 = M::field_info<0>;
  static_assert(F0::raw_name == "id_");
  static_assert(F0::is_required);
  static_assert(F0::has_attr<cfg_test::CustomTag>);
  static_assert(!F0::has_attr<cfg_test::SecondaryTag>);
  static_assert(F0::get_attr<cfg_test::CustomTag>().id == 10);

  using F1 = M::field_info<1>;
  static_assert(!F1::is_required);
  static_assert(F1::has_attr<cfg_test::SecondaryTag>);
  static_assert(F1::get_attr<cfg_test::CustomTag>().id == 20);
  static_assert(refl::index_of<&cfg_test::NonAggregateUser::secret_>() == 2);

  cfg_test::NonAggregateUser u{1, "alice", 7};
  CHECK(refl::get<"user_id">(u) == 1);
  CHECK(refl::get<1>(u) == "alice");

  auto tp = refl::tie_fields(u);
  static_assert(std::tuple_size_v<decltype(tp)> == 3);
  std::get<0>(tp) = 42;
  CHECK(u.id_ == 42);
  CHECK(!refl::dispatch_by_name(u, "ignored_", [](auto&) {}));
}

TEST_CASE("intrusive reflect_access private reflection") {
  static_assert(refl::has_intrusive_meta<cfg_test::IntrusiveSample>);
  static_assert(refl::reflectable<cfg_test::IntrusiveSample>);

  using M = refl::meta<cfg_test::IntrusiveSample>;
  static_assert(M::struct_name() == "Sample");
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
}
