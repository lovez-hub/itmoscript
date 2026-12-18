#include <gtest/gtest.h>
#include <lib/interpreter.h>
#include <sstream>

using interpreter::interpret;

TEST(StringTestSuite, BasicStringLiterals) {
  std::string code = R"(
        s1 = "Hello"
        s2 = "World"
        print(s1)
        print(s2)
    )";

  std::string expected = "HelloWorld";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StringTestSuite, EscapeSequences) {
  std::string code = R"(
        s1 = "Line1\nLine2"
        s2 = "Tab\tSeparated"
        s3 = "Quote: \"Hello\""
        s4 = "Backslash: \\"
        print(s1)
        print(s2)
        print(s3)
        print(s4)
    )";

  std::string expected =
      "Line1\nLine2Tab\tSeparatedQuote: \"Hello\"Backslash: \\";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StringTestSuite, StringConcatenation) {
  std::string code = R"(
        s1 = "Hello"
        s2 = "World"
        s3 = s1 + " " + s2
        print(s3)
    )";

  std::string expected = "Hello World";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StringTestSuite, StringSuffixRemoval) {
  std::string code = R"(
        s1 = "HelloWorld"
        s2 = s1 - "World"
        print(s2)
    )";

  std::string expected = "Hello";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StringTestSuite, StringRepetition) {
  std::string code = R"(
        s1 = "Ha" * 3
        s2 = "Hi" * 2.5
        print(s1)
        print(s2)
    )";

  std::string expected = "HaHaHaHiHiH";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StringTestSuite, StringComparison) {
  std::string code = R"(
        print("abc" < "def")
        print("abc" <= "abc")
        print("def" > "abc")
        print("abc" >= "abc")
        print("abc" == "abc")
        print("abc" != "def")
    )";

  std::string expected = "111111";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StringTestSuite, StringIndexing) {
  std::string code = R"(
        s = "Hello"
        print(s[0])
        print(s[1])
        print(s[-1])
        print(s[-2])
    )";

  std::string expected = "Heol";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StringTestSuite, StringSlicing) {
  std::string code = R"(
        s = "Hello"
        print(s[1:4])
        print(s[:3])
        print(s[2:])
        print(s[:])
    )";

  std::string expected = "ellHellloHello";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}
