#include <gtest/gtest.h>
#include <lib/interpreter.h>

#include <sstream>
#include <string>

namespace {
void checkScript(const std::string& code, const std::string& expected) {
  std::istringstream input(code);
  std::ostringstream output;
  ASSERT_TRUE(interpreter::interpret(input, output)) << code;
  EXPECT_EQ(output.str(), expected);
}

void rejectScript(const std::string& code) {
  std::istringstream input(code);
  std::ostringstream output;
  EXPECT_FALSE(interpreter::interpret(input, output)) << code;
}
}

TEST(InterpreterRegression, ScientificNumbersAndPower) {
  checkScript("print(1.25e-2, \" \", 2E+2)", "0.0125 200");
  checkScript("print(2 * 3 ^ 2, \" \", 2 ^ 3 ^ 2, \" \", -2 ^ 2, \" \", 2 ^ -1)",
              "18 512 -4 0.5");
}

TEST(InterpreterRegression, RejectsPartialAndNonFiniteNumbers) {
  checkScript(R"(print(parse_num("12x"), parse_num("nan"), parse_num("inf")))", "nilnilnil");
  checkScript(R"(print(parse_num(" 12.5 "), parse_num("1e2")))", "12.5100");
  rejectScript("print(1e-)");
  rejectScript("print(1e9999)");
}

TEST(InterpreterRegression, CallStackReflectsNestedCalls) {
  checkScript(R"(
    inner = function()
      return stacktrace()
    end function
    outer = function()
      return inner()
    end function
    print(outer(), " ", stacktrace())
  )", "main -> outer -> inner main");
}

TEST(InterpreterRegression, RejectsInvalidControlFlow) {
  rejectScript("break");
  rejectScript("continue");
  rejectScript("return 3");
  rejectScript(R"(
    stop = function()
      break
    end function
    for i in [1,2]
      stop()
    end for
  )");
}

TEST(InterpreterRegression, ReturnWithoutValueStopsAtLineEnd) {
  checkScript(R"(
    f = function()
      return
      print("should not run")
    end function
    print(f())
  )", "nil");
}

TEST(InterpreterRegression, ForLoopUsesOriginalElements) {
  checkScript(R"(
    items = [1, 2, 3]
    for item in items
      push(items, item)
    end for
    print(items)
  )", "[1, 2, 3, 1, 2, 3]");
}

TEST(InterpreterRegression, RejectsUnsupportedIndices) {
  rejectScript("print([1][999999999999999])");
  rejectScript("print([1][0.5])");
  rejectScript("print(rnd(999999999999999))");
}

TEST(InterpreterRegression, KeepsEscapedClosuresAlive) {
  checkScript(R"(
    make_add = function(n)
      return function(x)
        return x + n
      end function
    end function
    add = make_add(40)
    print(add(2))
  )", "42");
}

TEST(InterpreterRegression, SortsMixedTypesConsistently) {
  checkScript(R"(items = [3, "c", 2, "a", 1, nil] sort(items) print(items))",
              R"([nil, 1, 2, 3, "a", "c"])");
}

TEST(InterpreterRegression, RepeatsFractionalPrefixes) {
  checkScript(R"(print([1, 2] * 1.5, "abcd" * 1.5))", "[1, 2, 1]abcdab");
  rejectScript("print([1] * 999999999999999)");
}

TEST(InterpreterRegression, PreservesSmallNumbers) {
  checkScript("print(1 / 0.0000000001)", "10000000000");
  checkScript("print(parse_num(to_string(0.0000000123)) * 10000000000)", "123");
}

TEST(InterpreterRegression, ChecksRangeAndIndicesBeforeConversion) {
  rejectScript("print([1][0.5:])");
  rejectScript("insert([], 0.5, 1)");
  rejectScript("remove([1], 0.5)");
  rejectScript("print(range(1, 10, 0))");
  checkScript("print(round(3000000001.5))", "3000000002");
}

TEST(InterpreterRegression, ReleasesNestedFunctionEnvironments) {
  class Capture : public interpreter::AST {
   public:
    mutable std::weak_ptr<interpreter::Environment> captured;

    interpreter::ValuePtr evaluate(interpreter::EnvironmentPtr env) const override {
      captured = env;
      return std::make_shared<interpreter::Value>();
    }
  };

  auto marker = std::make_shared<Capture>();
  {
    std::istringstream input;
    std::ostringstream output;
    interpreter::Interpreter runtime;
    ASSERT_TRUE(runtime.interpret(R"(
      f = function()
        inner = function()
          return 42
        end function
        return inner
      end function
      print(f()())
    )", input, output));
    ASSERT_EQ(output.str(), "42");
    ASSERT_TRUE(runtime.interpret(std::vector<interpreter::ASTPtr>{marker}, output));
    ASSERT_FALSE(marker->captured.expired());
  }
  EXPECT_TRUE(marker->captured.expired());
}

TEST(InterpreterRegression, RejectsRangesThatCannotAdvance) {
  rejectScript("print(range(1e20, 2e20, 1))");
  rejectScript("print(range(0, 5, 10 ^ 1000))");
  checkScript("print(range(1, 0, -0.25))", "[1, 0.75, 0.5, 0.25]");
}

TEST(InterpreterRegression, LimitsRunawayCallsAndRestoresStack) {
  interpreter::Interpreter runtime;
  std::istringstream input;
  std::ostringstream output;
  EXPECT_FALSE(runtime.interpret("f = function() return f() end function f()", input, output));
  ASSERT_TRUE(runtime.interpret("print(stacktrace())", input, output));
  EXPECT_EQ(output.str(), "main");
}

TEST(InterpreterRegression, AliasedPrintUsesCurrentOutput) {
  interpreter::Interpreter runtime;
  std::istringstream input;
  std::ostringstream first;
  std::ostringstream second;
  ASSERT_TRUE(runtime.interpret("emit = print", input, first));
  ASSERT_TRUE(runtime.interpret("emit(42)", input, second));
  EXPECT_TRUE(first.str().empty());
  EXPECT_EQ(second.str(), "42");
}
