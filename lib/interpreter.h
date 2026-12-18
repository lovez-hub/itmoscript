#pragma once

#include <concepts>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

namespace interpreter {

class Environment;
class AST;
class Function;

using EnvironmentPtr = std::shared_ptr<Environment>;
using ASTPtr = std::shared_ptr<AST>;

struct Value;
using ValuePtr = std::shared_ptr<Value>;

template <typename T>
concept Numeric = std::is_arithmetic_v<T>;

template <typename T>
concept StringLike = std::convertible_to<T, std::string>;

template <typename T>
concept Callable = requires(T t) { t(); };

template <typename T>
struct is_value_type : std::false_type {};

template <>
struct is_value_type<double> : std::true_type {};

template <>
struct is_value_type<std::string> : std::true_type {};

template <typename T>
inline constexpr bool is_value_type_v = is_value_type<T>::value;

template <typename T>
using enable_if_numeric_t = std::enable_if_t<std::is_arithmetic_v<T>, T>;

template <typename T>
using enable_if_string_t =
    std::enable_if_t<std::is_convertible_v<T, std::string>, T>;

struct FunctionValue {
  std::vector<std::string> parameters;
  ASTPtr body;
  EnvironmentPtr closure;
  std::function<ValuePtr(const std::vector<ValuePtr>&, std::ostream&)>
      native_func;
  std::ostream* output;
  bool is_native;

  FunctionValue(std::vector<std::string> params, ASTPtr body,
                EnvironmentPtr closure)
      : parameters(std::move(params)),
        body(std::move(body)),
        closure(std::move(closure)),
        output(nullptr),
        is_native(false) {}

  FunctionValue(
      std::function<ValuePtr(const std::vector<ValuePtr>&, std::ostream&)> func,
      std::ostream& out)
      : native_func(std::move(func)), output(&out), is_native(true) {}

  ValuePtr call(const std::vector<ValuePtr>& arguments) const;
};

using ListType = std::vector<ValuePtr>;

struct Value : std::variant<std::monostate, double, std::string, ListType,
                            std::shared_ptr<FunctionValue>> {
  using std::variant<std::monostate, double, std::string, ListType,
                     std::shared_ptr<FunctionValue>>::variant;
};

template <class... Ts>
struct overload : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
overload(Ts...) -> overload<Ts...>;

template <typename T>
concept IsValueType =
    requires { std::holds_alternative<T>(std::declval<Value>()); };

template <typename T, typename... Args>
  requires std::constructible_from<T, Args...>
ValuePtr make_value(Args&&... args) {
  return std::make_shared<Value>(std::in_place_type<T>,
                                 std::forward<Args>(args)...);
}

std::string value_to_string(const Value& value);
bool values_equal(const Value& a, const Value& b);
ValuePtr clone_value(const Value& value);
bool is_truthy(const Value& value);

template <typename T>
bool holds_type(const Value& value) {
  return std::holds_alternative<T>(value);
}

template <typename T>
T& get_value(Value& value) {
  return std::get<T>(value);
}

template <typename T>
const T& get_value(const Value& value) {
  return std::get<T>(value);
}

enum class TokenType {
  LEFT_PAREN,
  RIGHT_PAREN,
  LEFT_BRACKET,
  RIGHT_BRACKET,
  COMMA,
  COLON,
  DOT,
  MINUS,
  PLUS,
  SLASH,
  STAR,
  PERCENT,
  CARET,

  EQUAL,
  EQUAL_EQUAL,
  BANG,
  BANG_EQUAL,
  LESS,
  LESS_EQUAL,
  GREATER,
  GREATER_EQUAL,

  PLUS_EQUAL,
  MINUS_EQUAL,
  SLASH_EQUAL,
  STAR_EQUAL,
  PERCENT_EQUAL,
  CARET_EQUAL,

  IDENTIFIER,
  STRING,
  NUMBER,

  IF,
  ELSE,
  THEN,
  FOR,
  WHILE,
  END,
  AND,
  OR,
  NOT,
  FUNCTION,
  RETURN,
  NIL,
  TRUE,
  FALSE,
  IN,
  BREAK,
  CONTINUE,

  EOF_TOKEN
};

class Token {
 public:
  TokenType type;
  std::string lexeme;
  double number_value;
  std::string string_value;
  int line;

  Token(TokenType type, const std::string& lexeme, int line);
  Token(TokenType type, const std::string& lexeme, double value, int line);
  Token(TokenType type, const std::string& lexeme, const std::string& value,
        int line);
};

struct ExecutionState {
  std::ostream* output = nullptr;
  std::vector<std::string> frames{"main"};
  std::vector<std::weak_ptr<FunctionValue>> closures;
};

class Environment {
 private:
  std::map<std::string, ValuePtr> values;
  EnvironmentPtr enclosing;

 public:
  std::shared_ptr<ExecutionState> state;

  Environment();
  explicit Environment(EnvironmentPtr enclosing);

  void define(const std::string& name, ValuePtr value);
  void assign(const std::string& name, ValuePtr value);
  ValuePtr get(const std::string& name);
  bool contains(const std::string& name) const;
  EnvironmentPtr getEnclosing() const;
};

class AST {
 public:
  virtual ~AST() = default;
  virtual ValuePtr evaluate(EnvironmentPtr env) const = 0;
};

class RuntimeError : public std::runtime_error {
 private:
  int line;

 public:
  RuntimeError(const std::string& message, int line);
  int getLine() const;
};

class Lexer {
 private:
  std::string source;
  std::vector<Token> tokens;
  int start = 0;
  int current = 0;
  int line = 1;

  std::map<std::string, TokenType> keywords;

  bool isAtEnd() const;
  bool match(char expected);
  char advance();
  char peek() const;
  char peekNext() const;
  void addToken(TokenType type);
  void addToken(TokenType type, double value);
  void addToken(TokenType type, const std::string& value);
  void string();
  void number();
  void identifier();
  void scanToken();

 public:
  explicit Lexer(std::string source);
  std::vector<Token> scanTokens();
};

class Call;
class Index;
class Slice;
class Block;
class If;
class While;
class For;
class Function;
class Return;
class Break;
class Continue;
class ExpressionStmt;
class ListLiteral;

class Interpreter {
 private:
  EnvironmentPtr global_env;
  std::istream* input_stream;

  void defineNativeFunctions();

  template <typename F>
    requires Callable<F>
  void defineNativeFunction(const std::string& name, F&& func) {
    auto native_func = [func = std::forward<F>(func)](
                           const std::vector<ValuePtr>& args,
                           std::ostream& output) -> ValuePtr {
      return func(args, output);
    };
    auto function_value =
        std::make_shared<FunctionValue>(native_func, *getCurrentOutput());
    global_env->define(name, std::make_shared<Value>(function_value));
  }

  std::ostream* getCurrentOutput() const;

 public:
  Interpreter();
  ~Interpreter();
  bool interpret(std::istream& input, std::ostream& output);
  bool interpret(const std::vector<ASTPtr>& statements, std::ostream& output);
  bool interpret(const std::string& source, std::istream& input,
                 std::ostream& output);
  ValuePtr evaluate(ASTPtr expression, EnvironmentPtr env);
  void execute(ASTPtr statement, EnvironmentPtr env);
  void executeBlock(const std::vector<ASTPtr>& statements, EnvironmentPtr env);
  void setInputStream(std::istream* input) { input_stream = input; }
  std::istream* getInputStream() const { return input_stream; }
};

bool interpret(std::istream& input, std::ostream& output);

}  // namespace interpreter
