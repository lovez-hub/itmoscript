#include <gtest/gtest.h>
#include <lib/interpreter.h>
#include <sstream>

using interpreter::interpret;

TEST(OperatorsTestSuite, CompoundAssignments) {
  std::string code = R"(
        x = 10
        x += 5
        print(x)

        x -= 3
        print(x)

        x *= 2
        print(x)

        x /= 4
        print(x)

        x %= 3
        print(x)

        x ^= 2
        print(x)
    )";

  std::string expected = "151224600";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(OperatorsTestSuite, LogicalOperators) {
  std::string code = R"(
        print(true and true)
        print(true and false)
        print(false and true)
        print(false and false)

        print(true or true)
        print(true or false)
        print(false or true)
        print(false or false)

        print(not true)
        print(not false)
    )";

  std::string expected = "1000111001";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(OperatorsTestSuite, UnaryOperators) {
  std::string code = R"(
        x = 5
        print(+x)
        print(-x)

        y = -10
        print(+y)
        print(-y)

        print(not 0)
        print(not 1)
        print(not nil)
    )";

  std::string expected = "5-5-1010101";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(OperatorsTestSuite, ArithmeticOperators) {
  std::string code = R"(
        print(10 + 5)
        print(10 - 5)
        print(10 * 5)
        print(10 / 5)
        print(10 % 3)
        print(2 ^ 3)
    )";

  std::string expected = "15550218";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(OperatorsTestSuite, ComparisonOperators) {
  std::string code = R"(
        print(5 == 5)
        print(5 != 5)
        print(5 < 10)
        print(5 <= 5)
        print(10 > 5)
        print(5 >= 5)

        print(nil == nil)
        print(nil != nil)
        print(5 == nil)
        print("hello" == "hello")
    )";

  std::string expected = "1011111001";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(OperatorsTestSuite, BooleanValues) {
  std::string code = R"(
        print(true)
        print(false)
        print(true == 1)
        print(false == 0)
        print(true != false)
    )";

  std::string expected = "10111";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(OperatorsTestSuite, NilOperations) {
  std::string code = R"(
        x = nil
        print(x)
        print(x == nil)
        print(x != nil)
        print(x == 0)
        print(x == false)
        print(x == "")
    )";

  std::string expected = "nil10000";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}
