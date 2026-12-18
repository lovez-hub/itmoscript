#include <gtest/gtest.h>
#include <lib/interpreter.h>
#include <sstream>

using interpreter::interpret;

TEST(ScopeTestSuite, GlobalVariables) {
  std::string code = R"(
        x = 10
        y = 20

        func = function()
            print(x)
            print(y)
        end function

        func()
    )";

  std::string expected = "1020";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ScopeTestSuite, LocalVariables) {
  std::string code = R"(
        func = function()
            local_var = 42
            print(local_var)
        end function

        func()


    )";

  std::string expected = "42";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ScopeTestSuite, ParameterShadowing) {
  std::string code = R"(
        x = 100

        func = function(x)

            print(x)
            x = x + 1
            print(x)
        end function

        func(5)
        print(x)
    )";

  std::string expected = "56100";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ScopeTestSuite, NestedFunctionScopes) {
  std::string code = R"(
        global_var = "global"

        outer_func = function()
            outer_var = "outer"

            inner_func = function()
                inner_var = "inner"
                print(global_var)
                print(outer_var)
                print(inner_var)
            end function

            inner_func()
            print(outer_var)
        end function

        outer_func()
        print(global_var)
    )";

  std::string expected = "globalouterinnerouterglobal";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ScopeTestSuite, FunctionParametersScope) {
  std::string code = R"(
        add = function(a, b)
            result = a + b
            return result
        end function

        x = add(3, 4)
        print(x)



    )";

  std::string expected = "7";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}

TEST(ScopeTestSuite, MultipleFunctionCalls) {
  std::string code = R"(
        counter = 0

        increment = function()
            counter = counter + 1
            return counter
        end function

        print(increment())
        print(increment())
        print(increment())
    )";

  std::string expected = "123";

  std::istringstream input(code);
  std::ostringstream output;

  ASSERT_TRUE(interpret(input, output));
  ASSERT_EQ(output.str(), expected);
}
