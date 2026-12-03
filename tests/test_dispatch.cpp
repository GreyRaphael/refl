#include "refl/refl.hpp"

#include <concepts>
#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>

#if ((defined(_MSVC_LANG) && _MSVC_LANG >= 202302L) || \
     (!defined(_MSVC_LANG) && __cplusplus >= 202302L)) && \
    __has_include(<expected>)
#  include <expected>
#endif

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

namespace {

template <typename E>
struct mini_unexpected {
  E err;
};

template <typename T, typename E>
struct mini_expected {
  using value_type = T;
  using error_type = E;
  using unexpected_type = mini_unexpected<E>;

  bool ok{true};
  T val{};
  E err{};

  constexpr mini_expected() = default;
  constexpr mini_expected(T v) : ok(true), val(v) {}
  constexpr mini_expected(unexpected_type u) : ok(false), err(u.err) {}

  explicit constexpr operator bool() const noexcept { return ok; }
  constexpr const T& operator*() const noexcept { return val; }
  constexpr const E& error() const noexcept { return err; }
  constexpr E& error() noexcept { return err; }
};

template <typename E>
struct mini_expected<void, E> {
  using value_type = void;
  using error_type = E;
  using unexpected_type = mini_unexpected<E>;

  bool ok{true};
  E err{};

  constexpr mini_expected() = default;
  constexpr mini_expected(unexpected_type u) : ok(false), err(u.err) {}

  explicit constexpr operator bool() const noexcept { return ok; }
  constexpr const E& error() const noexcept { return err; }
  constexpr E& error() noexcept { return err; }
};

struct Empty {};

struct BoolFirst {
  bool flag{true};
  int count{42};
  std::string tag{"ok"};
};

struct AllBools {
  bool a{true};
  bool b{false};
};

struct Sample {
  int a{1};
  double b{2.5};
  std::string c{"hi"};
};

struct Small1 {
  int f0{};
};

struct Small8 {
  int f0{}, f1{}, f2{}, f3{}, f4{}, f5{}, f6{}, f7{};
};

struct Small9 {
  int f0{}, f1{}, f2{}, f3{}, f4{}, f5{}, f6{}, f7{}, f8{};
};

struct Small32 {
  int f00{}, f01{}, f02{}, f03{}, f04{}, f05{}, f06{}, f07{};
  int f08{}, f09{}, f10{}, f11{}, f12{}, f13{}, f14{}, f15{};
  int f16{}, f17{}, f18{}, f19{}, f20{}, f21{}, f22{}, f23{};
  int f24{}, f25{}, f26{}, f27{}, f28{}, f29{}, f30{}, f31{};
};

struct Big33 {
  int f00{}, f01{}, f02{}, f03{}, f04{}, f05{}, f06{}, f07{};
  int f08{}, f09{}, f10{}, f11{}, f12{}, f13{}, f14{}, f15{};
  int f16{}, f17{}, f18{}, f19{}, f20{}, f21{}, f22{}, f23{};
  int f24{}, f25{}, f26{}, f27{}, f28{}, f29{}, f30{}, f31{};
  int f32{};
};

struct Big40 {
  int f00{}, f01{}, f02{}, f03{}, f04{}, f05{}, f06{}, f07{}, f08{}, f09{};
  int f10{}, f11{}, f12{}, f13{}, f14{}, f15{}, f16{}, f17{}, f18{}, f19{};
  int f20{}, f21{}, f22{}, f23{}, f24{}, f25{}, f26{}, f27{}, f28{}, f29{};
  int f30{}, f31{}, f32{}, f33{}, f34{}, f35{}, f36{}, f37{}, f38{}, f39{};
};

struct Big64 {
  int f00{}, f01{}, f02{}, f03{}, f04{}, f05{}, f06{}, f07{};
  int f08{}, f09{}, f10{}, f11{}, f12{}, f13{}, f14{}, f15{};
  int f16{}, f17{}, f18{}, f19{}, f20{}, f21{}, f22{}, f23{};
  int f24{}, f25{}, f26{}, f27{}, f28{}, f29{}, f30{}, f31{};
  int f32{}, f33{}, f34{}, f35{}, f36{}, f37{}, f38{}, f39{};
  int f40{}, f41{}, f42{}, f43{}, f44{}, f45{}, f46{}, f47{};
  int f48{}, f49{}, f50{}, f51{}, f52{}, f53{}, f54{}, f55{};
  int f56{}, f57{}, f58{}, f59{}, f60{}, f61{}, f62{}, f63{};
};

struct NonGenericExpVisitor {
  mini_expected<void, int> operator()(int&) const { return {}; }
};

struct NonGenericBoolMetaVisitor {
  bool operator()(int) const { return false; }
};

}  // namespace

TEST_CASE("for_each_field supports all visitor signatures and short-circuiting") {
  Sample s{10, 20.5, "ok"};

  double sum = 0.0;
  refl::for_each_field(s, [&](const auto& f) {
    if constexpr (std::is_arithmetic_v<std::remove_cvref_t<decltype(f)>>) {
      sum += static_cast<double>(f);
    }
  });
  CHECK(sum == doctest::Approx(30.5));

  // Const lvalue and rvalue for_each_field
  const Sample& cs = s;
  std::string const_names;
  refl::for_each_field(cs, [&](const auto&, std::string_view n) {
    const_names.append(n).push_back(',');
  });
  CHECK(const_names == "a,b,c,");

  std::string rval_names;
  refl::for_each_field(Sample{1, 2.0, "rv"}, [&](auto&, std::string_view n) {
    rval_names.append(n).push_back(',');
  });
  CHECK(rval_names == "a,b,c,");

  std::size_t idx_sum = 0;
  refl::for_each_field(s, [&](auto&, std::string_view, std::size_t i) {
    idx_sum += i;
  });
  CHECK(idx_sum == 3);

  // bool short-circuit: stop at index 0, stop at index 1, and complete true
  std::size_t stop0 = 0;
  CHECK(!refl::for_each_field(s, [&](auto&, auto) -> bool {
    ++stop0;
    return false;
  }));
  CHECK(stop0 == 1);

  std::size_t visited = 0;
  bool done = refl::for_each_field(s, [&](auto&, auto info) -> bool {
    ++visited;
    return decltype(info)::index < 1;
  });
  CHECK(!done);
  CHECK(visited == 2);

  std::size_t all_visited = 0;
  CHECK(refl::for_each_field(s, [&](auto&, auto) -> bool {
    ++all_visited;
    return true;
  }));
  CHECK(all_visited == 3);

  // expected<void, E> short-circuit & full success
  std::size_t exp_visited = 0;
  auto exp_res = refl::for_each_field(
      s, [&](auto&, auto info) -> mini_expected<void, int> {
        ++exp_visited;
        if constexpr (decltype(info)::index == 1) {
          return mini_unexpected<int>{404};
        }
        else {
          return {};
        }
      });
  CHECK(!exp_res);
  CHECK(exp_res.error() == 404);
  CHECK(exp_visited == 2);

  std::size_t exp_all = 0;
  auto exp_ok =
      refl::for_each_field(s, [&](auto&, auto) -> mini_expected<void, int> {
        ++exp_all;
        return {};
      });
  CHECK(bool(exp_ok));
  CHECK(exp_all == 3);
}

TEST_CASE("for_each_meta works with non-empty and empty structs") {
  std::size_t count = 0;
  std::string joined;
  refl::for_each_meta<Sample>([&](auto info) {
    ++count;
    joined.append(info.name).push_back(':');
  });
  CHECK(count == 3);
  CHECK(joined == "a:b:c:");

  std::size_t stopped_at = 0;
  bool all = refl::for_each_meta<Sample>([&](auto info) -> bool {
    stopped_at = decltype(info)::index;
    return decltype(info)::index == 0;
  });
  CHECK(!all);
  CHECK(stopped_at == 1);

  CHECK(refl::for_each_meta<Sample>([](auto) -> bool { return true; }));

  // expected<void, E> short-circuits on the first error and propagates it.
  std::size_t exp_visited = 0;
  auto exp_err = refl::for_each_meta<Sample>(
      [&](auto info) -> mini_expected<void, int> {
        ++exp_visited;
        if constexpr (decltype(info)::index == 1) {
          return mini_unexpected<int>{7};
        }
        else {
          return {};
        }
      });
  static_assert(std::same_as<decltype(exp_err), mini_expected<void, int>>);
  CHECK(!exp_err);
  CHECK(exp_err.error() == 7);
  CHECK(exp_visited == 2);

  std::size_t exp_all = 0;
  auto exp_ok = refl::for_each_meta<Sample>([&](auto) -> mini_expected<void, int> {
    ++exp_all;
    return {};
  });
  CHECK(bool(exp_ok));
  CHECK(exp_all == 3);

  // Empty struct for_each_meta with explicit DefaultRet = bool & non-generic bool
  CHECK(refl::for_each_meta<Empty, bool>([](auto) { return false; }));
  CHECK(refl::for_each_meta<Empty>(NonGenericBoolMetaVisitor{}));
  refl::for_each_meta<Empty>([](auto f) { f.not_there(); });
}

TEST_CASE("dispatch_by_index, dispatch_by_name, bool propagation and hint") {
  Sample s{};
  std::size_t hint = 0;

  auto r1 = refl::dispatch_by_name_with_hint(
      s, "a", hint, [](auto& f, auto) -> mini_expected<void, int> {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
          f = 77;
        }
        return {};
      });
  REQUIRE(r1);
  CHECK(*r1 == true);
  CHECK(hint == 1);
  CHECK(s.a == 77);

  auto r2 = refl::dispatch_by_name_with_hint(
      s, "b", hint, [](auto& f, auto) -> mini_expected<void, int> {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, double>) {
          f = 9.5;
        }
        return {};
      });
  REQUIRE(r2);
  CHECK(*r2 == true);
  CHECK(hint == 2);
  CHECK(s.b == doctest::Approx(9.5));

  // Last field wraps hint back to 0 (count - 1 -> 0).
  hint = 0;
  auto r3 = refl::dispatch_by_name_with_hint(
      s, "c", hint, [](auto&, auto) -> mini_expected<void, int> {
        return mini_unexpected<int>{777};
      });
  CHECK(!r3);
  CHECK(r3.error() == 777);
  CHECK(hint == 0);

  // Out-of-range hint recovers and missing key preserves hint.
  hint = 999;
  CHECK(refl::dispatch_by_name_with_hint(s, "b", hint, [](auto&) {}));
  CHECK(hint == 2);
  CHECK(!refl::dispatch_by_name_with_hint(s, "missing", hint, [](auto&) {}));
  CHECK(hint == 2);
  CHECK(refl::dispatch_by_name_with_hint(s, "c", hint, [](auto&) {}));
  CHECK(hint == 0);

  // bool-returning visitor propagates false/true across dispatch_by_*.
  CHECK(!refl::dispatch_by_index(s, 0, [](auto&) -> bool { return false; }));
  CHECK(refl::dispatch_by_index(s, 0, [](auto&) -> bool { return true; }));
  CHECK(!refl::dispatch_by_name(s, "b", [](auto&) -> bool { return false; }));
  CHECK(refl::dispatch_by_name(s, "b", [](auto&) -> bool { return true; }));
  CHECK(!refl::dispatch_by_name_with_hint(
      s, "a", hint, [](auto&) -> bool { return false; }));
  CHECK(refl::dispatch_by_name_with_hint(
      s, "a", hint, [](auto&) -> bool { return true; }));

  // Heterogeneous return visitor works through outer dispatch_by_* wrappers.
  CHECK(refl::dispatch_by_name(s, "a", [](auto& f) { return f; }));
  CHECK(refl::dispatch_by_index(s, 1, [](auto& f) { return f; }));

  auto r4 = refl::dispatch_by_name(
      s, "missing",
      [](auto&, auto) -> mini_expected<void, int> { return {}; });
  REQUIRE(r4);
  CHECK(*r4 == false);

  auto r5 = refl::dispatch_by_index(
      s, 5, [](auto&, auto) -> mini_expected<void, int> { return {}; });
  REQUIRE(r5);
  CHECK(*r5 == false);

  // Const object dispatch and dispatch_by_index_unchecked.
  const Sample& cs = s;
  int read_a = 0;
  refl::dispatch_by_index_unchecked(cs, 0, [&](const auto& f) {
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
      read_a = f;
    }
  });
  CHECK(read_a == 77);
}

TEST_CASE("return protocol is derived from all fields, not just the first") {
  BoolFirst s;
  auto echo = [](auto& f) { return f; };

  // Heterogeneous returns (bool, int, string) are treated as plain visitors.
  CHECK(refl::dispatch_by_name(s, "count", echo));
  CHECK(refl::dispatch_by_name(s, "flag", echo));
  CHECK(refl::dispatch_by_name(s, "tag", echo));
  CHECK(!refl::dispatch_by_name(s, "missing", echo));
  CHECK(refl::dispatch_by_index(s, 1, echo));
  CHECK(!refl::dispatch_by_index(s, 3, echo));
  std::size_t hint = 0;
  CHECK(refl::dispatch_by_name_with_hint(s, "count", hint, echo));
  CHECK(hint == 2);
  CHECK(!refl::dispatch_by_name_with_hint(s, "missing", hint, echo));
  std::size_t visited = 0;
  refl::for_each_field(s, [&](auto& f) {
    ++visited;
    return f;
  });
  CHECK(visited == 3);

  // A bool visitor that is only bool for the first field must not short-circuit.
  std::size_t first_only_bool = 0;
  refl::for_each_field(s, [&](auto& f) {
    ++first_only_bool;
    if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, bool>) {
      return false;
    }
    else {
      return 1;
    }
  });
  CHECK(first_only_bool == 3);

  // Reference-returning bool visitors still follow the bool protocol.
  AllBools ab;
  CHECK(refl::dispatch_by_name(ab, "a", [](auto& f) -> bool& { return f; }));
  CHECK(!refl::dispatch_by_name(ab, "b", [](auto& f) -> bool& { return f; }));
  CHECK(!refl::dispatch_by_name(ab, "c", [](auto& f) -> bool& { return f; }));
  CHECK(!refl::for_each_field(ab, [](auto& f) -> bool& { return f; }));
}

TEST_CASE("dispatch_by_index_unchecked across N=1,8,9,32,33,40,64 with const & expected") {
  Small1 s1{};
  refl::dispatch_by_index_unchecked(s1, 0, [](auto& f) { f = 11; });
  CHECK(s1.f0 == 11);

  Small8 s8{};
  refl::dispatch_by_index_unchecked(s8, 7, [](auto& f) { f = 88; });
  CHECK(s8.f7 == 88);

  Small9 s9{};
  refl::dispatch_by_index_unchecked(s9, 8, [](auto& f) { f = 99; });
  CHECK(s9.f8 == 99);

  Small32 s32{};
  refl::dispatch_by_index_unchecked(s32, 31, [](auto& f) { f = 320; });
  CHECK(s32.f31 == 320);

  Big33 b33{};
  b33.f32 = 330;
  CHECK(refl::dispatch_by_index_unchecked(b33, 32, [](auto& f) -> bool {
    f += 5;
    return f == 335;
  }));
  CHECK(b33.f32 == 335);
  CHECK(!refl::dispatch_by_index(b33, 32, [](auto&) -> bool { return false; }));

  const Big33& cb33 = b33;
  auto exp33 = refl::dispatch_by_index_unchecked(
      cb33, 32, [](const auto& f) -> mini_expected<void, int> {
        if (f != 335) {
          return mini_unexpected<int>{99};
        }
        return {};
      });
  CHECK(bool(exp33));

  Big40 b40{};
  refl::dispatch_by_index_unchecked(b40, 39, [](auto& f) { f = 400; });
  CHECK(b40.f39 == 400);
  const Big40& cb40 = b40;
  auto exp40 = refl::dispatch_by_index_unchecked(
      cb40, 39, [](const auto& f) -> mini_expected<void, int> {
        if (f != 400) {
          return mini_unexpected<int>{40};
        }
        return {};
      });
  CHECK(bool(exp40));

  Big64 b64{};
  for (std::size_t i = 0; i < 64; ++i) {
    refl::dispatch_by_index_unchecked(
        b64, i, [i](auto& f) { f = static_cast<int>(i + 1); });
  }
  CHECK(b64.f00 == 1);
  CHECK(b64.f63 == 64);

  auto exp64 = refl::dispatch_by_index(
      b64, 63, [](auto&, auto info) -> mini_expected<void, int> {
        if constexpr (decltype(info)::index == 63) {
          return mini_unexpected<int>{640};
        }
        else {
          return {};
        }
      });
  CHECK(!exp64);
  CHECK(exp64.error() == 640);
}

TEST_CASE("empty struct dispatch and generic/variadic visitor safety") {
  Empty e{};
  // Variadic lambda invocable with 0 args must STILL be called 0 times!
  std::size_t variadic_calls = 0;
  refl::for_each_field(e, [&](auto&...) { ++variadic_calls; });
  CHECK(variadic_calls == 0);

  // Generic lambda touching nonexistent field must NOT be instantiated for Empty
  CHECK(!refl::dispatch_by_name(e, "x", [](auto& f) { f.not_there(); }));
  CHECK(!refl::dispatch_by_index(e, 0, [](auto& f) { f.not_there(); }));
  std::size_t hint = 0;
  CHECK(!refl::dispatch_by_name_with_hint(
      e, "x", hint, [](auto& f) { f.not_there(); }));
  refl::for_each_field(e, [](auto& f) { f.not_there(); });

  auto f_bool =
      refl::for_each_field<bool>(e, [](auto& f) -> bool { return f.ok(); });
  static_assert(std::same_as<decltype(f_bool), bool>);
  CHECK(f_bool);

  NonGenericExpVisitor ngv;
  auto ngr = refl::dispatch_by_name(e, "x", ngv);
  static_assert(std::same_as<decltype(ngr), mini_expected<bool, int>>);
  REQUIRE(ngr);
  CHECK(*ngr == false);

  auto fgr = refl::for_each_field(e, ngv);
  static_assert(std::same_as<decltype(fgr), mini_expected<void, int>>);
  CHECK(bool(fgr));

  auto expl = refl::dispatch_by_name<mini_expected<void, int>>(
      e, "x", [](auto& f, auto) -> mini_expected<void, int> {
        f.not_there();
        return {};
      });
  static_assert(std::same_as<decltype(expl), mini_expected<bool, int>>);
  REQUIRE(expl);
  CHECK(*expl == false);

  auto exp_idx = refl::dispatch_by_index<mini_expected<void, int>>(
      e, 0, [](auto& f, auto) -> mini_expected<void, int> {
        f.not_there();
        return {};
      });
  static_assert(std::same_as<decltype(exp_idx), mini_expected<bool, int>>);
  REQUIRE(exp_idx);
  CHECK(*exp_idx == false);
}

#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202202L
TEST_CASE("C++23 std::expected<void, E> integration") {
  Sample s{1, 2.0, "std"};
  auto ok = refl::for_each_field(
      s, [](auto&, auto info) -> std::expected<void, std::string> {
        if constexpr (decltype(info)::index == 1) {
          return std::unexpected<std::string>("bad_field");
        }
        else {
          return {};
        }
      });
  CHECK(!ok);
  CHECK(ok.error() == "bad_field");

  auto disp_ok = refl::dispatch_by_name(
      s, "a", [](auto& f) -> std::expected<void, int> {
        if constexpr (std::same_as<std::remove_cvref_t<decltype(f)>, int>) {
          f = 99;
        }
        return {};
      });
  static_assert(std::same_as<decltype(disp_ok), std::expected<bool, int>>);
  REQUIRE(disp_ok.has_value());
  CHECK(*disp_ok == true);
  CHECK(s.a == 99);

  auto disp_miss = refl::dispatch_by_name(
      s, "none", [](auto&) -> std::expected<void, int> { return {}; });
  REQUIRE(disp_miss.has_value());
  CHECK(*disp_miss == false);

  auto meta_err = refl::for_each_meta<Sample>(
      [](auto info) -> std::expected<void, std::string> {
        if constexpr (decltype(info)::index == 2) {
          return std::unexpected<std::string>("meta_bad");
        }
        else {
          return {};
        }
      });
  static_assert(std::same_as<decltype(meta_err), std::expected<void, std::string>>);
  CHECK(!meta_err);
  CHECK(meta_err.error() == "meta_bad");

  Empty e{};
  auto empty_std_exp = refl::dispatch_by_name<std::expected<void, int>>(
      e, "x", [](auto& f) -> std::expected<void, int> {
        f.not_there();
        return {};
      });
  static_assert(
      std::same_as<decltype(empty_std_exp), std::expected<bool, int>>);
  REQUIRE(empty_std_exp.has_value());
  CHECK(*empty_std_exp == false);
}
#endif
