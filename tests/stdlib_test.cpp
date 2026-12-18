#include <gtest/gtest.h>
#include <lib/interpreter.h>
#include <sstream>

using interpreter::interpret;

TEST(StdlibTestSuite, MathFunctions) {
  std::string code = R"(
        print(abs(-5))
        print(abs(5))
        print(ceil(3.2))
        print(floor(3.8))
        print(round(3.5))
        print(round(3.4))
        print(sqrt(16))
        print(sqrt(25))
    )";

  std::string expected = "55434345";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, NumberConversion) {
  std::string code = R"(
        print(parse_num("123"))
        print(parse_num("3.14"))
        print(parse_num("invalid"))
        print(to_string(42))
        print(to_string(3.14))
    )";

  std::string expected = "1233.14nil423.14";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, StringFunctions) {
  std::string code = R"(
        print(len("hello"))
        print(len(""))
        print(lower("HELLO"))
        print(upper("hello"))
        print(lower("HeLLo WoRLd"))
    )";

  std::string expected = "50helloHELLOhello world";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, StringSplitJoin) {
  std::string code = R"(
        parts = split("a,b,c", ",")
        print(parts)
        print(join(parts, "-"))

        chars = split("hello", "")
        print(chars)
        print(join(chars, "|"))
    )";

  std::string expected =
      "[\"a\", \"b\", \"c\"]a-b-c[\"h\", \"e\", \"l\", \"l\", \"o\"]h|e|l|l|o";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, StringReplace) {
  std::string code = R"(
        s1 = replace("hello world", "world", "universe")
        print(s1)

        s2 = replace("abcabc", "a", "X")
        print(s2)

        s3 = replace("test", "xyz", "ABC")
        print(s3)
    )";

  std::string expected = "hello universeXbcXbctest";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, PrintFunctions) {
  std::string code = R"(
        print("Hello")
        print(" ")
        print("World")
        println("!")
        println("Next line")
    )";

  std::string expected = "Hello World!\nNext line\n";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, ListLength) {
  std::string code = R"(
        print(len([]))
        print(len([1]))
        print(len([1, 2, 3]))
        print(len([[1, 2], [3, 4]]))
    )";

  std::string expected = "0132";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, ListPushPop) {
  std::string code = R"(
        list = [1, 2]
        push(list, 3)
        print(list)

        x = pop(list)
        print(x)
        print(list)

        push(list, "hello")
        print(list)
    )";

  std::string expected = "[1, 2, 3]3[1, 2][1, 2, \"hello\"]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, ListInsertRemove) {
  std::string code = R"(
        list = [1, 3, 5]
        insert(list, 1, 2)
        print(list)

        x = remove(list, 2)
        print(x)
        print(list)

        insert(list, 0, 0)
        print(list)
    )";

  std::string expected = "[1, 2, 3, 5]3[1, 2, 5][0, 1, 2, 5]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, ListSort) {
  std::string code = R"(
        numbers = [3, 1, 4, 1, 5]
        sort(numbers)
        print(numbers)

        strings = ["c", "a", "b"]
        sort(strings)
        print(strings)
    )";

  std::string expected = "[1, 1, 3, 4, 5][\"a\", \"b\", \"c\"]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, RangeFunctions) {
  std::string code = R"(
        print(range(5))
        print(range(2, 5))
        print(range(0, 10, 2))
        print(range(5, 0, -1))
    )";

  std::string expected =
      "[0, 1, 2, 3, 4][2, 3, 4][0, 2, 4, 6, 8][5, 4, 3, 2, 1]";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, RandomFunction) {
  std::string code = R"(

        x = rnd(1)
        print(x >= 0 and x < 1)

        y = rnd(10)
        print(y >= 0 and y < 10)
    )";

  std::string expected = "11";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, StacktraceFunction) {
  std::string code = R"(
        trace = stacktrace()
        print(trace != nil)
    )";

  std::string expected = "1";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, RoundFunctionWithNegativeNumbers) {
  std::string code = R"(
        print(round(2.5))
        print(round(3.5))
        print(round(4.5))
        print(round(5.5))
        print(round(2.4))
        print(round(2.6))
        print(round(-2.5))
        print(round(-3.5))
    )";

  std::string expected = "244623-2-4";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, ReadFunction) {
  std::string code = R"(
        try_read = function()
            result = read()
            return result
        end function

        result = try_read()
        print("Read completed: ")
        print(result == "")
    )";

  std::string expected = "Read completed: 1";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(StdlibTestSuite, ReadFunctionWithInput) {
  std::string code = R"(
        println("Enter your name:")
        name = read()
        println("Hello, " + name + "!")

        println("Enter a number:")
        num_str = read()
        num = parse_num(num_str)

        if num != nil then
            println("Your number doubled is: " + to_string(num * 2))
        else
            println("Invalid number")
        end if
    )";

  std::string input_data = "Alice\n42\n";
  std::string expected =
      "Enter your name:\nHello, Alice!\nEnter a number:\nYour number doubled "
      "is: 84\n";

  std::istringstream input_stream(input_data);
  std::ostringstream output;

  interpreter::Interpreter interp;
  ASSERT_TRUE(interp.interpret(code, input_stream, output));
  ASSERT_EQ(output.str(), expected);
}
