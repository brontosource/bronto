// SPDX-License-Identifier: 0BSD

#include <bronto/bronto.hpp>
#include <cstdint>

BRONTO_INLINE()
void f() {}

struct New {};
using Old BRONTO_INLINE() = New;

#if BRONTO_REFACTOR
#error This should never be executed because `BRONTO_REFACTOR` is not defined during compilation, only during the tool execution.
#endif

struct DeclRule : bronto::rewrite_decl {
  struct BRONTO_USAGE(required) Required : bronto::rewrite_expr {};
  struct BRONTO_USAGE(allowed) Allowed : bronto::rewrite_expr {};
  struct BRONTO_USAGE(forbidden) Forbidden : bronto::rewrite_expr {};
};

struct RuleDefault : bronto::rewrite_decl {
  BRONTO_BEFORE()
  void before() { int var; }

  BRONTO_AFTER()
  void after() { int var; }
};

struct RuleStrict : bronto::rewrite_decl {
  BRONTO_BEFORE("strict")
  void before() { int var; }

  BRONTO_AFTER("strict")
  void after() { int var; }
};

struct RuleLoose : bronto::rewrite_decl {
  BRONTO_BEFORE("loose")
  void before() { int var; }

  BRONTO_AFTER("loose")
  void after() { int var; }
};

struct TypeRule : bronto::rewrite_type {
  using before BRONTO_BEFORE() = std::int32_t;
  using after BRONTO_AFTER()   = std::int64_t;
};

struct ExprRule : bronto::rewrite_expr {
  BRONTO_BEFORE()
  int before(int x BRONTO_BINDS(bronto::literal)) { return x * 2; }
};

#if __cplusplus >= 201103L

// Helpers shared by the SFINAE checks below.
namespace test_support {

template <typename T>
T&& declval();

template <typename T, typename U>
struct is_same {
  enum : bool { value = false };
};

template <typename T>
struct is_same<T, T> {
  enum : bool { value = true };
};

// A class exposing a char-pointer `data()` and a `size()`.
struct StringLike {
  char const* data() const;
  unsigned long size() const;
};

// A class with a char-pointer `data()` but no `size()`.
struct NoSize {
  char const* data() const;
};

}  // namespace test_support

// The two-argument `bronto::eval(value, tag)` overload accepts `value` only
// when it is a non-class type or a class exposing a char-pointer `data()` and a
// `size()`. These checks exercise that SFINAE gate in unevaluated contexts.
namespace eval_test {

using test_support::declval;
using test_support::is_same;
using test_support::NoSize;
using test_support::StringLike;

struct Kb {};
// Our SFINAE check doesn't verify that the operator accepts the type in the
// first argument. The validation for that is done within the tool, so this
// operator's signature doesn't matter.
Kb operator""_kb(unsigned long long);

// True iff `bronto::eval(value, 0_kb)` is well-formed for a value of type `T`.
template <typename T>
class is_udl_evaluable {
  template <typename U>
  static auto test(int) -> decltype(bronto::eval(declval<U>(), 0_kb), char());
  template <typename U>
  static long test(...);

 public:
  enum : bool { value = sizeof(test<T>(0)) == sizeof(char) };
};

// Accepted: non-class types (integers, floating point, characters, pointers).
static_assert(is_udl_evaluable<int>::value, "int is evaluable");
static_assert(is_udl_evaluable<double>::value, "double is evaluable");
static_assert(is_udl_evaluable<char>::value, "char is evaluable");
static_assert(is_udl_evaluable<char const*>::value,
              "char pointer is evaluable");

// Accepted: a class exposing a char-pointer `data()` and a `size()`.
static_assert(is_udl_evaluable<StringLike>::value,
              "class with char-pointer data() and size() is evaluable");

// Rejected: a class with `size()` but a non-char-pointer `data()`.
struct IntData {
  int const* data() const;
  unsigned long size() const;
};
static_assert(not is_udl_evaluable<IntData>::value,
              "class with non-char-pointer data() is not evaluable");

// Rejected: a class with `data()` but no `size()`.
static_assert(not is_udl_evaluable<NoSize>::value,
              "class with data() but no size() is not evaluable");

// Rejected: a class exposing neither `data()` nor `size()`.
struct Plain {};
static_assert(not is_udl_evaluable<Plain>::value,
              "plain class is not evaluable");

// The one-argument `bronto::eval(value)` is declared to return the type of the
// literal written in its place.
static_assert(is_same<decltype(bronto::eval(1)), int>::value,
              "an integer evaluates to its own type");
static_assert(is_same<decltype(bronto::eval(1.5)), double>::value,
              "a floating-point value evaluates to its own type");
static_assert(is_same<decltype(bronto::eval("abc")), char const*>::value,
              "a string literal evaluates to a char pointer");
static_assert(is_same<decltype(bronto::eval(u"abc")), char16_t const*>::value,
              "a char16_t string literal evaluates to a char16_t pointer");
static_assert(is_same<decltype(bronto::eval(StringLike())), char const*>::value,
              "a string-like class evaluates to a char pointer");

// Explicit template arguments name the type `value` is converted to.
static_assert(is_same<decltype(bronto::eval<long>(1)), long>::value,
              "an explicit integer type is the result type");
static_assert(is_same<decltype(bronto::eval<bool>(1)), bool>::value,
              "an explicit bool is the result type");
static_assert(
    is_same<decltype(bronto::eval<char const*>("abc")), char const*>::value,
    "an explicit char pointer evaluates to a char pointer");
static_assert(is_same<decltype(bronto::eval<StringLike>(StringLike())),
                      char const*>::value,
              "an explicit string-like class evaluates to a char pointer");

}  // namespace eval_test

// `bronto::rename(declaration, f)` accepts `f` only when invoking it with a
// `char const*` yields a string of `char`. Which types count as strings is
// covered by the `eval_test` checks above; these check that `rename` applies
// that gate to the result of `f` and requires its code unit to be `char`.
namespace rename_test {

using test_support::declval;
using test_support::is_same;
using test_support::NoSize;
using test_support::StringLike;

// True iff `bronto::rename(declaration, f)` is well-formed for a
// `declaration` of type `D` and an `f` of type `F`.
template <typename F, typename D = int&>
class is_renamable {
  template <typename G, typename E>
  static auto test(int)
      -> decltype(bronto::rename(declval<E>(), declval<G>()), char());
  template <typename G, typename E>
  static long test(...);

 public:
  enum : bool { value = sizeof(test<F, D>(0)) == sizeof(char) };
};

template <typename R>
struct Returns {
  R operator()(char const*) const;
};

// Accepted: `f` returns a `char` string.
static_assert(is_renamable<Returns<char const*> >::value,
              "a callable returning a char pointer is accepted");
static_assert(is_renamable<Returns<StringLike> >::value,
              "a callable returning a char string-like class is accepted");
static_assert(is_renamable<char const* (*)(char const*)>::value,
              "a function pointer is accepted");

// Rejected: `f` returns a string of another code unit, or no string at all.
static_assert(not is_renamable<Returns<wchar_t const*> >::value,
              "a callable returning a wchar_t pointer is rejected");
static_assert(not is_renamable<Returns<NoSize> >::value,
              "a callable returning a non-string class is rejected");
static_assert(not is_renamable<Returns<void> >::value,
              "a callable returning void is rejected");

// Rejected: `f` cannot be invoked with a `char const*`.
struct TakesInt {
  char const* operator()(int) const;
};
static_assert(not is_renamable<TakesInt>::value,
              "a callable taking an int is rejected");
static_assert(not is_renamable<int>::value, "a non-callable is rejected");

// The declaration must be an lvalue.
static_assert(is_renamable<Returns<char const*>, void (&)()>::value,
              "a function declaration is accepted");
static_assert(not is_renamable<Returns<char const*>, int>::value,
              "a prvalue is rejected as the declaration");

static_assert(is_same<decltype(bronto::rename(declval<int&>(),
                                              declval<Returns<char const*> >())),
                      void>::value,
              "bronto::rename returns void");

struct Renamed {
  constexpr char const* operator()(char const*) const { return "renamed"; }
};

// `bronto::rename` written as a statement of its own in a `BRONTO_AFTER()`
// function body.
struct RenameRule : bronto::rewrite_decl {
  BRONTO_BEFORE()
  void before() { int var; }

  BRONTO_AFTER()
  void after() {
    int var;
    bronto::rename(var, Renamed());
  }
};

}  // namespace rename_test

#endif  // __cplusplus >= 201103L

int main() { return 0; }
