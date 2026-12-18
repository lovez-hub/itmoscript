#include <gtest/gtest.h>
#include <lib/interpreter.h>
#include <sstream>

using interpreter::interpret;

TEST(ListTestSuite, BasicListCreation) {
  std::string code = R"(
        list1 = [1, 2, 3]
        list2 = ["a", "b", "c"]
        list3 = []
        print(list1)
        print(list2)
        print(list3)
    )";

  std::string expected = "[1, 2, 3][\"a\", \"b\", \"c\"][]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ListTestSuite, ListIndexing) {
  std::string code = R"(
        list = [10, 20, 30, 40]
        print(list[0])
        print(list[1])
        print(list[-1])
        print(list[-2])
    )";

  std::string expected = "10204030";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ListTestSuite, ListSlicing) {
  std::string code = R"(
        list = [1, 2, 3, 4, 5]
        print(list[1:4])
        print(list[:3])
        print(list[2:])
        print(list[:])
    )";

  std::string expected = "[2, 3, 4][1, 2, 3][3, 4, 5][1, 2, 3, 4, 5]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ListTestSuite, ListConcatenation) {
  std::string code = R"(
        list1 = [1, 2]
        list2 = [3, 4]
        list3 = list1 + list2
        print(list3)
    )";

  std::string expected = "[1, 2, 3, 4]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ListTestSuite, ListRepetition) {
  std::string code = R"(
        list1 = [1, 2] * 3
        list2 = ["a"] * 2
        print(list1)
        print(list2)
    )";

  std::string expected = "[1, 2, 1, 2, 1, 2][\"a\", \"a\"]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ListTestSuite, MixedTypeList) {
  std::string code = R"(
        list = [1, "hello", [2, 3], true, nil]
        print(list)
    )";

  std::string expected = "[1, \"hello\", [2, 3], 1, nil]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ListTestSuite, NestedLists) {
  std::string code = R"(
        list = [[1, 2], [3, 4]]
        print(list[0])
        print(list[1][0])
    )";

  std::string expected = "[1, 2]3";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}
