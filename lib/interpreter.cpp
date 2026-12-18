#include "interpreter.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <limits>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <iostream>
#include <sstream>
#include <type_traits>

namespace interpreter {

template <typename... Args>
void print_all(std::ostream& out, Args&&... args) {
  (out << ... << args);
}

template <typename... Args>
std::string concat_all(Args&&... args) {
  std::ostringstream oss;
  (oss << ... << args);
  return oss.str();
}

template <typename T>
struct value_type_index;

template <>
struct value_type_index<std::monostate> : std::integral_constant<size_t, 0> {};

template <>
struct value_type_index<double> : std::integral_constant<size_t, 1> {};

template <>
struct value_type_index<std::string> : std::integral_constant<size_t, 2> {};

template <>
struct value_type_index<ListType> : std::integral_constant<size_t, 3> {};

template <>
struct value_type_index<std::shared_ptr<FunctionValue>>
    : std::integral_constant<size_t, 4> {};

std::string value_to_string(const Value& value) {
  return std::visit(
      overload{
          [](std::monostate) { return std::string("nil"); },
          [](double d) {
            if (d == std::floor(d) && std::abs(d) < 1e15) {
              return std::to_string(static_cast<long long>(d));
            }
            char buffer[64];
            auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), d);
            if (error != std::errc{}) throw RuntimeError("Invalid number", 0);
            return std::string(buffer, end);
          },
          [](const std::string& s) { return s; },
          [](const ListType& list) {
            std::string result = "[";
            for (size_t i = 0; i < list.size(); ++i) {
              if (i > 0) result += ", ";
              if (std::holds_alternative<std::string>(*list[i])) {
                result += "\"" + value_to_string(*list[i]) + "\"";
              } else {
                result += value_to_string(*list[i]);
              }
            }
            result += "]";
            return result;
          },
          [](const std::shared_ptr<FunctionValue>&) {
            return std::string("<function>");
          }},
      value);
}

bool values_equal(const Value& a, const Value& b) {
  return std::visit(
      overload{
          [](std::monostate, std::monostate) { return true; },
          [](double a, double b) { return std::abs(a - b) < 1e-9; },
          [](const std::string& a, const std::string& b) { return a == b; },
          [](const ListType& a, const ListType& b) {
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); ++i) {
              if (!values_equal(*a[i], *b[i])) return false;
            }
            return true;
          },
          [](const std::shared_ptr<FunctionValue>& a,
             const std::shared_ptr<FunctionValue>& b) { return a == b; },
          [](const auto&, const auto&) { return false; }},
      a, b);
}

ValuePtr clone_value(const Value& value) {
  return std::visit(
      overload{[](std::monostate) -> ValuePtr {
                 return std::make_shared<Value>(std::monostate{});
               },
               [](double d) -> ValuePtr { return std::make_shared<Value>(d); },
               [](const std::string& s) -> ValuePtr {
                 return std::make_shared<Value>(s);
               },
               [](const ListType& list) -> ValuePtr {
                 ListType cloned;
                 cloned.reserve(list.size());
                 for (const auto& elem : list) {
                   cloned.push_back(clone_value(*elem));
                 }
                 return std::make_shared<Value>(cloned);
               },
               [](const std::shared_ptr<FunctionValue>& func) -> ValuePtr {
                 return std::make_shared<Value>(func);
               }},
      value);
}

bool is_truthy(const Value& value) {
  return std::visit(overload{[](std::monostate) { return false; },
                             [](double d) { return d != 0.0; },
                             [](const std::string& s) { return !s.empty(); },
                             [](const ListType& list) { return !list.empty(); },
                             [](const auto&) { return true; }},
                    value);
}

static int checkedInteger(double value) {
  if (!std::isfinite(value) || std::trunc(value) != value ||
      value < std::numeric_limits<int>::min() ||
      value > std::numeric_limits<int>::max()) {
    throw RuntimeError("Expected an integer in range", 0);
  }
  return static_cast<int>(value);
}

template <typename Sequence>
static ValuePtr repeat(const Sequence& items, double count) {
  Sequence result;
  if (items.empty() || count <= 0) return std::make_shared<Value>(result);
  const int copies = checkedInteger(std::floor(count));
  const auto extra = static_cast<size_t>(items.size() * (count - copies));
  if (static_cast<size_t>(copies) > (result.max_size() - extra) / items.size()) {
    throw RuntimeError("Result is too large", 0);
  }
  result.reserve(items.size() * copies + extra);
  for (int i = 0; i < copies; ++i) {
    result.insert(result.end(), items.begin(), items.end());
  }
  result.insert(result.end(), items.begin(), items.begin() + extra);
  return std::make_shared<Value>(std::move(result));
}

ValuePtr binary_operation(const Value& left, const Token& operator_,
                          const Value& right) {
  switch (operator_.type) {
    case TokenType::PLUS:
      return std::visit(
          overload{[](double a, double b) -> ValuePtr {
                     return std::make_shared<Value>(a + b);
                   },
                   [](const std::string& a, const std::string& b) -> ValuePtr {
                     return std::make_shared<Value>(a + b);
                   },
                   [](const ListType& a, const ListType& b) -> ValuePtr {
                     ListType result = a;
                     result.reserve(a.size() + b.size());
                     result.insert(result.end(), b.begin(), b.end());
                     return std::make_shared<Value>(result);
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator +"),
                         operator_.line);
                   }},
          left, right);

    case TokenType::MINUS:
      return std::visit(
          overload{[](double a, double b) -> ValuePtr {
                     return std::make_shared<Value>(a - b);
                   },
                   [](const std::string& a, const std::string& b) -> ValuePtr {
                     if (a.length() >= b.length() &&
                         a.substr(a.length() - b.length()) == b) {
                       return std::make_shared<Value>(
                           a.substr(0, a.length() - b.length()));
                     }
                     return std::make_shared<Value>(a);
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator -"),
                         operator_.line);
                   }},
          left, right);

    case TokenType::STAR:
      return std::visit(
          overload{[](double a, double b) -> ValuePtr {
                     return std::make_shared<Value>(a * b);
                   },
                   [&](const std::string& s, double n) -> ValuePtr {
                     return repeat(s, n);
                   },
                   [&](double n, const std::string& s) -> ValuePtr {
                     return binary_operation(Value(s), operator_, Value(n));
                   },
                   [](const ListType& list, double n) -> ValuePtr {
                     return repeat(list, n);
                   },
                   [&](double n, const ListType& list) -> ValuePtr {
                     return binary_operation(Value(list), operator_, Value(n));
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator *"),
                         operator_.line);
                   }},
          left, right);

    case TokenType::SLASH:
      return std::visit(
          overload{[&](double a, double b) -> ValuePtr {
                     if (b == 0) {
                       throw RuntimeError("Division by zero", operator_.line);
                     }
                     return std::make_shared<Value>(a / b);
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator /"),
                         operator_.line);
                   }},
          left, right);

    case TokenType::PERCENT:
      return std::visit(
          overload{[&](double a, double b) -> ValuePtr {
                     if (b == 0) {
                       throw RuntimeError("Modulo by zero", operator_.line);
                     }
                     return std::make_shared<Value>(std::fmod(a, b));
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator %"),
                         operator_.line);
                   }},
          left, right);

    case TokenType::CARET:
      return std::visit(
          overload{[](double a, double b) -> ValuePtr {
                     return std::make_shared<Value>(std::pow(a, b));
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator ^"),
                         operator_.line);
                   }},
          left, right);

    case TokenType::EQUAL_EQUAL:
      return std::make_shared<Value>(values_equal(left, right) ? 1.0 : 0.0);

    case TokenType::BANG_EQUAL:
      return std::make_shared<Value>(values_equal(left, right) ? 0.0 : 1.0);

    case TokenType::GREATER:
      return std::visit(
          overload{[](double a, double b) -> ValuePtr {
                     return std::make_shared<Value>(a > b ? 1.0 : 0.0);
                   },
                   [](const std::string& a, const std::string& b) -> ValuePtr {
                     return std::make_shared<Value>(a > b ? 1.0 : 0.0);
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator >"),
                         operator_.line);
                   }},
          left, right);

    case TokenType::GREATER_EQUAL:
      return std::visit(
          overload{[](double a, double b) -> ValuePtr {
                     return std::make_shared<Value>(a >= b ? 1.0 : 0.0);
                   },
                   [](const std::string& a, const std::string& b) -> ValuePtr {
                     return std::make_shared<Value>(a >= b ? 1.0 : 0.0);
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator >="),
                         operator_.line);
                   }},
          left, right);

    case TokenType::LESS:
      return std::visit(
          overload{[](double a, double b) -> ValuePtr {
                     return std::make_shared<Value>(a < b ? 1.0 : 0.0);
                   },
                   [](const std::string& a, const std::string& b) -> ValuePtr {
                     return std::make_shared<Value>(a < b ? 1.0 : 0.0);
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator <"),
                         operator_.line);
                   }},
          left, right);

    case TokenType::LESS_EQUAL:
      return std::visit(
          overload{[](double a, double b) -> ValuePtr {
                     return std::make_shared<Value>(a <= b ? 1.0 : 0.0);
                   },
                   [](const std::string& a, const std::string& b) -> ValuePtr {
                     return std::make_shared<Value>(a <= b ? 1.0 : 0.0);
                   },
                   [&](const auto&, const auto&) -> ValuePtr {
                     throw RuntimeError(
                         concat_all("Invalid operands for operator <="),
                         operator_.line);
                   }},
          left, right);

    default:
      throw RuntimeError(concat_all("Unknown binary operator"), operator_.line);
  }
}

Token::Token(TokenType type, const std::string& lexeme, int line)
    : type(type), lexeme(lexeme), line(line) {}

Token::Token(TokenType type, const std::string& lexeme, double value, int line)
    : type(type), lexeme(lexeme), number_value(value), line(line) {}

Token::Token(TokenType type, const std::string& lexeme,
             const std::string& value, int line)
    : type(type), lexeme(lexeme), string_value(value), line(line) {}

Environment::Environment() : state(std::make_shared<ExecutionState>()) {}

Environment::Environment(EnvironmentPtr enclosing)
    : enclosing(enclosing),
      state(enclosing ? enclosing->state : std::make_shared<ExecutionState>()) {}

void Environment::define(const std::string& name, ValuePtr value) {
  values[name] = value;
}

void Environment::assign(const std::string& name, ValuePtr value) {
  if (values.find(name) != values.end()) {
    values[name] = value;
    return;
  }

  if (enclosing != nullptr) {
    enclosing->assign(name, value);
    return;
  }

  throw RuntimeError(concat_all("Undefined variable '", name, "'"), 0);
}

ValuePtr Environment::get(const std::string& name) {
  if (values.find(name) != values.end()) {
    return values[name];
  }

  if (enclosing != nullptr) {
    return enclosing->get(name);
  }

  throw RuntimeError(concat_all("Undefined variable '", name, "'"), 0);
}

bool Environment::contains(const std::string& name) const {
  if (values.find(name) != values.end()) {
    return true;
  }

  if (enclosing != nullptr) {
    return enclosing->contains(name);
  }

  return false;
}

EnvironmentPtr Environment::getEnclosing() const { return enclosing; }

RuntimeError::RuntimeError(const std::string& message, int line)
    : std::runtime_error(message), line(line) {}

int RuntimeError::getLine() const { return line; }

class ReturnException : public std::exception {
 public:
  ValuePtr value;
  ReturnException(ValuePtr value) : value(value) {}
};

class BreakException : public std::exception {};
class ContinueException : public std::exception {};

bool isTruthy(const Value& value) { return is_truthy(value); }

class ExpressionStmt : public AST {
 public:
  ASTPtr expression;

  ExpressionStmt(ASTPtr expression) : expression(expression) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    expression->evaluate(env);
    return std::make_shared<Value>(std::monostate{});
  }
};

class Block : public AST {
 public:
  std::vector<ASTPtr> statements;

  Block(std::vector<ASTPtr> statements) : statements(std::move(statements)) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    ValuePtr result = std::make_shared<Value>(std::monostate{});

    for (const auto& statement : statements) {
      result = statement->evaluate(env);
    }

    return result;
  }
};

class If : public AST {
 public:
  ASTPtr condition;
  ASTPtr thenBranch;
  ASTPtr elseBranch;

  If(ASTPtr condition, ASTPtr thenBranch, ASTPtr elseBranch = nullptr)
      : condition(condition), thenBranch(thenBranch), elseBranch(elseBranch) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    if (is_truthy(*condition->evaluate(env))) {
      return thenBranch->evaluate(env);
    } else if (elseBranch != nullptr) {
      return elseBranch->evaluate(env);
    }
    return std::make_shared<Value>(std::monostate{});
  }
};

class While : public AST {
 public:
  ASTPtr condition;
  ASTPtr body;

  While(ASTPtr condition, ASTPtr body) : condition(condition), body(body) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    ValuePtr result = std::make_shared<Value>(std::monostate{});

    try {
      while (is_truthy(*condition->evaluate(env))) {
        try {
          result = body->evaluate(env);
        } catch (const ContinueException&) {
          continue;
        }
      }
    } catch (const BreakException&) {
    }

    return result;
  }
};

class For : public AST {
 public:
  std::string variable;
  ASTPtr iterable;
  ASTPtr body;

  For(const std::string& variable, ASTPtr iterable, ASTPtr body)
      : variable(variable), iterable(iterable), body(body) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    ValuePtr result = std::make_shared<Value>(std::monostate{});
    ValuePtr iterableValue = iterable->evaluate(env);

    auto iterateOverValue = [&](const auto& container) {
      for (const auto& element : container) {
        env->define(variable, element);
        try {
          result = body->evaluate(env);
        } catch (const ContinueException&) {
          continue;
        } catch (const BreakException&) {
          break;
        }
      }
    };

    try {
      std::visit(overload{[&](const ListType& list) {
                            iterateOverValue(ListType(list));
                          },
                          [&](const std::string& str) {
                            std::vector<ValuePtr> chars;
                            chars.reserve(str.length());
                            for (char c : str) {
                              chars.push_back(
                                  std::make_shared<Value>(std::string(1, c)));
                            }
                            iterateOverValue(chars);
                          },
                          [&](const auto&) {
                            throw RuntimeError(
                                concat_all("Object is not iterable"), 0);
                          }},
                 *iterableValue);
    } catch (const BreakException&) {
    }

    return result;
  }
};

class Return : public AST {
 public:
  ASTPtr value;

  Return(ASTPtr value = nullptr) : value(value) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    ValuePtr returnValue = std::make_shared<Value>(std::monostate{});
    if (value != nullptr) {
      returnValue = value->evaluate(env);
    }
    throw ReturnException(returnValue);
  }
};

class Break : public AST {
 public:
  ValuePtr evaluate(EnvironmentPtr) const override {
    throw BreakException();
  }
};

class Continue : public AST {
 public:
  ValuePtr evaluate(EnvironmentPtr) const override {
    throw ContinueException();
  }
};

class ListLiteral : public AST {
 public:
  std::vector<ASTPtr> elements;

  ListLiteral(std::vector<ASTPtr> elements) : elements(std::move(elements)) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    ListType result;
    result.reserve(elements.size());

    for (const auto& element : elements) {
      result.push_back(element->evaluate(env));
    }

    return std::make_shared<Value>(result);
  }
};

class Index : public AST {
 public:
  ASTPtr object;
  ASTPtr index;

  Index(ASTPtr object, ASTPtr index) : object(object), index(index) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    ValuePtr objectValue = object->evaluate(env);
    ValuePtr indexValue = index->evaluate(env);

    return std::visit(
        overload{[&](const std::string& str) -> ValuePtr {
                   if (!std::holds_alternative<double>(*indexValue)) {
                     throw RuntimeError("String index must be a number", 0);
                   }

                   double idx = std::get<double>(*indexValue);
                   int intIdx = checkedInteger(idx);

                   if (intIdx < 0) {
                     intIdx += str.length();
                   }

                   if (intIdx < 0 || intIdx >= static_cast<int>(str.length())) {
                     throw RuntimeError("String index out of bounds", 0);
                   }

                   return std::make_shared<Value>(std::string(1, str[intIdx]));
                 },
                 [&](const ListType& list) -> ValuePtr {
                   if (!std::holds_alternative<double>(*indexValue)) {
                     throw RuntimeError("List index must be a number", 0);
                   }

                   double idx = std::get<double>(*indexValue);
                   int intIdx = checkedInteger(idx);

                   if (intIdx < 0) {
                     intIdx += list.size();
                   }

                   if (intIdx < 0 || intIdx >= static_cast<int>(list.size())) {
                     throw RuntimeError("List index out of bounds", 0);
                   }

                   return list[intIdx];
                 },
                 [&](const auto&) -> ValuePtr {
                   throw RuntimeError("Object is not indexable", 0);
                 }},
        *objectValue);
  }
};

class Slice : public AST {
 public:
  ASTPtr object;
  ASTPtr start;
  ASTPtr end;

  Slice(ASTPtr object, ASTPtr start = nullptr, ASTPtr end = nullptr)
      : object(object), start(start), end(end) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    ValuePtr objectValue = object->evaluate(env);

    auto getIndex = [&](ASTPtr indexExpr, int defaultValue, int size) -> int {
      if (indexExpr == nullptr) return defaultValue;
      ValuePtr indexValue = indexExpr->evaluate(env);

      if (!std::holds_alternative<double>(*indexValue)) {
        throw RuntimeError("Slice indices must be numbers", 0);
      }

      int idx = checkedInteger(std::get<double>(*indexValue));
      if (idx < 0) idx += size;
      return std::max(0, std::min(idx, size));
    };

    return std::visit(
        overload{[&](const std::string& str) -> ValuePtr {
                   int size = static_cast<int>(str.length());
                   int startIdx = getIndex(start, 0, size);
                   int endIdx = getIndex(end, size, size);

                   if (startIdx >= endIdx) {
                     return std::make_shared<Value>(std::string(""));
                   }

                   return std::make_shared<Value>(
                       str.substr(startIdx, endIdx - startIdx));
                 },
                 [&](const ListType& list) -> ValuePtr {
                   int size = static_cast<int>(list.size());
                   int startIdx = getIndex(start, 0, size);
                   int endIdx = getIndex(end, size, size);

                   if (startIdx >= endIdx) {
                     return std::make_shared<Value>(ListType{});
                   }

                   ListType result(list.begin() + startIdx,
                                   list.begin() + endIdx);
                   return std::make_shared<Value>(result);
                 },
                 [&](const auto&) -> ValuePtr {
                   throw RuntimeError("Object is not sliceable", 0);
                 }},
        *objectValue);
  }
};

class Literal : public AST {
 public:
  ValuePtr value;
  Literal(ValuePtr value) : value(value) {}
  ValuePtr evaluate(EnvironmentPtr) const override { return value; }
};

class Variable : public AST {
 public:
  std::string name;
  Variable(const std::string& name) : name(name) {}
  ValuePtr evaluate(EnvironmentPtr env) const override {
    return env->get(name);
  }
};

class Binary : public AST {
 public:
  ASTPtr left;
  Token operator_;
  ASTPtr right;

  Binary(ASTPtr left, Token operator_, ASTPtr right)
      : left(left), operator_(operator_), right(right) {}

  ValuePtr evaluate(EnvironmentPtr env) const override;
};

class Unary : public AST {
 public:
  Token operator_;
  ASTPtr operand;

  Unary(Token operator_, ASTPtr operand)
      : operator_(operator_), operand(operand) {}

  ValuePtr evaluate(EnvironmentPtr env) const override;
};

class Assignment : public AST {
 public:
  std::string name;
  Token operator_;
  ASTPtr value;

  Assignment(const std::string& name, Token operator_, ASTPtr value)
      : name(name), operator_(operator_), value(value) {}

  ValuePtr evaluate(EnvironmentPtr env) const override;
};

class Call : public AST {
 public:
  ASTPtr callee;
  std::vector<ASTPtr> arguments;
  int line;

  Call(ASTPtr callee, std::vector<ASTPtr> arguments, int line)
      : callee(callee), arguments(arguments), line(line) {}

  ValuePtr evaluate(EnvironmentPtr env) const override;
};

class Function : public AST {
 public:
  std::vector<std::string> parameters;
  ASTPtr body;
  EnvironmentPtr closure;

  Function(std::vector<std::string> parameters, ASTPtr body,
           EnvironmentPtr closure)
      : parameters(std::move(parameters)), body(body), closure(closure) {}

  ValuePtr evaluate(EnvironmentPtr env) const override {
    auto function = std::make_shared<FunctionValue>(parameters, body, env);
    auto& closures = env->state->closures;
    if (closures.size() == closures.capacity()) {
      std::erase_if(closures, [](const auto& entry) { return entry.expired(); });
    }
    closures.push_back(function);
    return std::make_shared<Value>(std::move(function));
  }

  virtual ValuePtr call(const std::vector<ValuePtr>& arguments) const {
    if (arguments.size() != parameters.size()) {
      throw RuntimeError(concat_all("Expected ", parameters.size(),
                                    " arguments but got ", arguments.size()),
                         0);
    }

    EnvironmentPtr environment = std::make_shared<Environment>(closure);

    for (size_t i = 0; i < parameters.size(); ++i) {
      environment->define(parameters[i], arguments[i]);
    }

    try {
      body->evaluate(environment);
    } catch (const ReturnException& returnValue) {
      return returnValue.value;
    }

    return std::make_shared<Value>(std::monostate{});
  }
};

class NativeFunction : public Function {
 public:
  std::function<ValuePtr(const std::vector<ValuePtr>&, std::ostream&)> func;
  std::ostream* output;

  template <typename Func>
  NativeFunction(Func&& func, std::ostream& output)
      : Function({}, nullptr, nullptr),
        func(std::forward<Func>(func)),
        output(&output) {}

  ValuePtr call(const std::vector<ValuePtr>& arguments) const override {
    return func(arguments, *output);
  }
};

ValuePtr Binary::evaluate(EnvironmentPtr env) const {
  if (operator_.type == TokenType::AND) {
    ValuePtr leftValue = left->evaluate(env);
    if (!is_truthy(*leftValue)) return leftValue;
    return right->evaluate(env);
  }

  if (operator_.type == TokenType::OR) {
    ValuePtr leftValue = left->evaluate(env);
    if (is_truthy(*leftValue)) return leftValue;
    return right->evaluate(env);
  }

  ValuePtr leftValue = left->evaluate(env);
  ValuePtr rightValue = right->evaluate(env);
  return binary_operation(*leftValue, operator_, *rightValue);
}

ValuePtr Unary::evaluate(EnvironmentPtr env) const {
  ValuePtr operandValue = operand->evaluate(env);

  switch (operator_.type) {
    case TokenType::MINUS:
      return std::visit(
          overload{
              [](double d) -> ValuePtr { return std::make_shared<Value>(-d); },
              [&](const auto&) -> ValuePtr {
                throw RuntimeError("Operand must be a number", operator_.line);
              }},
          *operandValue);

    case TokenType::PLUS:
      return std::visit(
          overload{
              [](double d) -> ValuePtr { return std::make_shared<Value>(d); },
              [&](const auto&) -> ValuePtr {
                throw RuntimeError("Operand must be a number", operator_.line);
              }},
          *operandValue);

    case TokenType::NOT:
      return std::make_shared<Value>(is_truthy(*operandValue) ? 0.0 : 1.0);

    default:
      throw RuntimeError("Unknown unary operator", operator_.line);
  }
}

ValuePtr Assignment::evaluate(EnvironmentPtr env) const {
  ValuePtr val = value->evaluate(env);

  if (operator_.type == TokenType::EQUAL) {
    if (env->contains(name)) {
      env->assign(name, val);
    } else {
      env->define(name, val);
    }
    return val;
  }

  ValuePtr currentValue = env->get(name);
  ValuePtr result;

  switch (operator_.type) {
    case TokenType::PLUS_EQUAL: {
      Token plusOp(TokenType::PLUS, "+=", operator_.line);
      result = binary_operation(*currentValue, plusOp, *val);
      break;
    }
    case TokenType::MINUS_EQUAL: {
      Token minusOp(TokenType::MINUS, "-=", operator_.line);
      result = binary_operation(*currentValue, minusOp, *val);
      break;
    }
    case TokenType::STAR_EQUAL: {
      Token starOp(TokenType::STAR, "*=", operator_.line);
      result = binary_operation(*currentValue, starOp, *val);
      break;
    }
    case TokenType::SLASH_EQUAL: {
      Token slashOp(TokenType::SLASH, "/=", operator_.line);
      result = binary_operation(*currentValue, slashOp, *val);
      break;
    }
    case TokenType::PERCENT_EQUAL: {
      Token percentOp(TokenType::PERCENT, "%=", operator_.line);
      result = binary_operation(*currentValue, percentOp, *val);
      break;
    }
    case TokenType::CARET_EQUAL: {
      Token caretOp(TokenType::CARET, "^=", operator_.line);
      result = binary_operation(*currentValue, caretOp, *val);
      break;
    }
    default:
      throw RuntimeError("Unknown assignment operator", operator_.line);
  }

  env->assign(name, result);
  return result;
}

ValuePtr Call::evaluate(EnvironmentPtr env) const {
  ValuePtr calleeValue = callee->evaluate(env);

  std::vector<ValuePtr> arguments;
  arguments.reserve(this->arguments.size());

  for (const auto& argument : this->arguments) {
    arguments.push_back(argument->evaluate(env));
  }

  return std::visit(
      overload{[&](const std::shared_ptr<FunctionValue>& func) -> ValuePtr {
                 if (func->is_native) {
                   if (env->state->output) {
                     return func->native_func(arguments, *env->state->output);
                   }
                   return func->call(arguments);
                 }
                 auto& frames = env->state->frames;
                 if (frames.size() >= 256) {
                   throw RuntimeError("Maximum call depth exceeded", line);
                 }
                 auto variable = std::dynamic_pointer_cast<Variable>(callee);
                 frames.push_back(variable ? variable->name : "<function>");
                 struct CallScope {
                   std::vector<std::string>& frames;
                   ~CallScope() { frames.pop_back(); }
                 } scope{frames};
                 return func->call(arguments);
               },
               [&](const auto&) -> ValuePtr {
                 throw RuntimeError("Object is not callable", line);
               }},
      *calleeValue);
}

ValuePtr FunctionValue::call(const std::vector<ValuePtr>& arguments) const {
  if (is_native) {
    return native_func(arguments, *output);
  }

  if (arguments.size() != parameters.size()) {
    throw RuntimeError(concat_all("Expected ", parameters.size(),
                                  " arguments but got ", arguments.size()),
                       0);
  }

  EnvironmentPtr environment = std::make_shared<Environment>(closure);

  for (size_t i = 0; i < parameters.size(); ++i) {
    environment->define(parameters[i], arguments[i]);
  }

  try {
    body->evaluate(environment);
  } catch (const ReturnException& returnValue) {
    return returnValue.value;
  }

  return std::make_shared<Value>(std::monostate{});
}

Lexer::Lexer(std::string source) : source(std::move(source)) {
  keywords["and"] = TokenType::AND;
  keywords["or"] = TokenType::OR;
  keywords["not"] = TokenType::NOT;
  keywords["if"] = TokenType::IF;
  keywords["else"] = TokenType::ELSE;
  keywords["then"] = TokenType::THEN;
  keywords["for"] = TokenType::FOR;
  keywords["while"] = TokenType::WHILE;
  keywords["function"] = TokenType::FUNCTION;
  keywords["return"] = TokenType::RETURN;
  keywords["nil"] = TokenType::NIL;
  keywords["true"] = TokenType::TRUE;
  keywords["false"] = TokenType::FALSE;
  keywords["in"] = TokenType::IN;
  keywords["end"] = TokenType::END;
  keywords["break"] = TokenType::BREAK;
  keywords["continue"] = TokenType::CONTINUE;
}

bool Lexer::isAtEnd() const {
  return current >= static_cast<int>(source.length());
}

bool Lexer::match(char expected) {
  if (isAtEnd()) return false;
  if (source[current] != expected) return false;
  current++;
  return true;
}

char Lexer::advance() { return source[current++]; }

char Lexer::peek() const {
  if (isAtEnd()) return '\0';
  return source[current];
}

char Lexer::peekNext() const {
  if (current + 1 >= static_cast<int>(source.length())) return '\0';
  return source[current + 1];
}

void Lexer::addToken(TokenType type) {
  std::string text = source.substr(start, current - start);
  tokens.emplace_back(type, text, line);
}

void Lexer::addToken(TokenType type, double value) {
  std::string text = source.substr(start, current - start);
  tokens.emplace_back(type, text, value, line);
}

void Lexer::addToken(TokenType type, const std::string& value) {
  std::string text = source.substr(start, current - start);
  tokens.emplace_back(type, text, value, line);
}

void Lexer::string() {
  while (peek() != '"' && !isAtEnd()) {
    if (peek() == '\n') line++;
    if (peek() == '\\' && peekNext() != '\0') {
      advance();
      advance();
    } else {
      advance();
    }
  }

  if (isAtEnd()) {
    throw RuntimeError("Unterminated string", line);
  }

  advance();

  std::string value = source.substr(start + 1, current - start - 2);

  std::string processed;
  for (size_t i = 0; i < value.length(); ++i) {
    if (value[i] == '\\' && i + 1 < value.length()) {
      switch (value[i + 1]) {
        case 'n':
          processed += '\n';
          break;
        case 't':
          processed += '\t';
          break;
        case 'r':
          processed += '\r';
          break;
        case '\\':
          processed += '\\';
          break;
        case '"':
          processed += '"';
          break;
        default:
          processed += value[i + 1];
          break;
      }
      i++;
    } else {
      processed += value[i];
    }
  }

  addToken(TokenType::STRING, processed);
}

void Lexer::number() {
  while (std::isdigit(static_cast<unsigned char>(peek()))) advance();

  if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peekNext()))) {
    advance();
    while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
  }

  if (peek() == 'e' || peek() == 'E') {
    advance();
    if (peek() == '-' || peek() == '+') advance();
    if (!std::isdigit(static_cast<unsigned char>(peek()))) {
      throw RuntimeError("Missing exponent", line);
    }
    while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
  }

  try {
    addToken(TokenType::NUMBER, std::stod(source.substr(start, current - start)));
  } catch (const std::out_of_range&) {
    throw RuntimeError("Number out of range", line);
  }
}

void Lexer::identifier() {
  while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_') {
    advance();
  }

  std::string text = source.substr(start, current - start);
  TokenType type = TokenType::IDENTIFIER;
  auto it = keywords.find(text);
  if (it != keywords.end()) {
    type = it->second;
  }

  addToken(type);
}

void Lexer::scanToken() {
  char c = advance();
  switch (c) {
    case '(':
      addToken(TokenType::LEFT_PAREN);
      break;
    case ')':
      addToken(TokenType::RIGHT_PAREN);
      break;
    case '[':
      addToken(TokenType::LEFT_BRACKET);
      break;
    case ']':
      addToken(TokenType::RIGHT_BRACKET);
      break;
    case ',':
      addToken(TokenType::COMMA);
      break;
    case ':':
      addToken(TokenType::COLON);
      break;
    case '.':
      addToken(TokenType::DOT);
      break;
    case '-':
      if (match('=')) {
        addToken(TokenType::MINUS_EQUAL);
      } else {
        addToken(TokenType::MINUS);
      }
      break;
    case '+':
      if (match('=')) {
        addToken(TokenType::PLUS_EQUAL);
      } else {
        addToken(TokenType::PLUS);
      }
      break;
    case '/':
      if (match('/')) {
        while (peek() != '\n' && !isAtEnd()) advance();
      } else if (match('=')) {
        addToken(TokenType::SLASH_EQUAL);
      } else {
        addToken(TokenType::SLASH);
      }
      break;
    case '*':
      if (match('=')) {
        addToken(TokenType::STAR_EQUAL);
      } else {
        addToken(TokenType::STAR);
      }
      break;
    case '%':
      if (match('=')) {
        addToken(TokenType::PERCENT_EQUAL);
      } else {
        addToken(TokenType::PERCENT);
      }
      break;
    case '^':
      if (match('=')) {
        addToken(TokenType::CARET_EQUAL);
      } else {
        addToken(TokenType::CARET);
      }
      break;
    case '!':
      if (match('=')) {
        addToken(TokenType::BANG_EQUAL);
      } else {
        addToken(TokenType::BANG);
      }
      break;
    case '=':
      if (match('=')) {
        addToken(TokenType::EQUAL_EQUAL);
      } else {
        addToken(TokenType::EQUAL);
      }
      break;
    case '<':
      if (match('=')) {
        addToken(TokenType::LESS_EQUAL);
      } else {
        addToken(TokenType::LESS);
      }
      break;
    case '>':
      if (match('=')) {
        addToken(TokenType::GREATER_EQUAL);
      } else {
        addToken(TokenType::GREATER);
      }
      break;
    case ' ':
    case '\r':
    case '\t':
      break;
    case '\n':
      line++;
      break;
    case '"':
      string();
      break;
    default:
      if (std::isdigit(static_cast<unsigned char>(c))) {
        number();
      } else if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
        identifier();
      } else {
        throw RuntimeError("Unexpected character: " + std::string(1, c), line);
      }
      break;
  }
}

std::vector<Token> Lexer::scanTokens() {
  while (!isAtEnd()) {
    start = current;
    scanToken();
  }

  tokens.emplace_back(TokenType::EOF_TOKEN, "", line);
  return tokens;
}

class Parser {
 private:
  std::vector<Token> tokens;
  int current = 0;
  int functionDepth = 0;
  int loopDepth = 0;

  bool isAtEnd() const { return peek().type == TokenType::EOF_TOKEN; }
  Token peek() const { return tokens[current]; }
  Token previous() const { return tokens[current - 1]; }
  bool check(TokenType type) const {
    if (isAtEnd()) return false;
    return peek().type == type;
  }
  Token advance() {
    if (!isAtEnd()) current++;
    return previous();
  }
  bool match(std::initializer_list<TokenType> types) {
    for (TokenType type : types) {
      if (check(type)) {
        advance();
        return true;
      }
    }
    return false;
  }
  Token consume(TokenType type, const std::string& message) {
    if (check(type)) return advance();
    throw RuntimeError(message, peek().line);
  }

  ASTPtr expression() { return assignment(); }
  ASTPtr assignment() {
    ASTPtr expr = logicalOr();

    if (match({TokenType::EQUAL, TokenType::PLUS_EQUAL, TokenType::MINUS_EQUAL,
               TokenType::STAR_EQUAL, TokenType::SLASH_EQUAL,
               TokenType::PERCENT_EQUAL, TokenType::CARET_EQUAL})) {
      Token equals = previous();
      ASTPtr value = assignment();

      auto var = std::dynamic_pointer_cast<Variable>(expr);
      if (var) {
        return std::make_shared<Assignment>(var->name, equals, value);
      }

      throw RuntimeError("Invalid assignment target", equals.line);
    }

    return expr;
  }

  ASTPtr logicalOr() {
    ASTPtr expr = logicalAnd();

    while (match({TokenType::OR})) {
      Token operator_ = previous();
      ASTPtr right = logicalAnd();
      expr = std::make_shared<Binary>(expr, operator_, right);
    }

    return expr;
  }

  ASTPtr logicalAnd() {
    ASTPtr expr = equality();

    while (match({TokenType::AND})) {
      Token operator_ = previous();
      ASTPtr right = equality();
      expr = std::make_shared<Binary>(expr, operator_, right);
    }

    return expr;
  }

  ASTPtr equality() {
    ASTPtr expr = comparison();

    while (match({TokenType::BANG_EQUAL, TokenType::EQUAL_EQUAL})) {
      Token operator_ = previous();
      ASTPtr right = comparison();
      expr = std::make_shared<Binary>(expr, operator_, right);
    }

    return expr;
  }

  ASTPtr comparison() {
    ASTPtr expr = term();

    while (match({TokenType::GREATER, TokenType::GREATER_EQUAL, TokenType::LESS,
                  TokenType::LESS_EQUAL})) {
      Token operator_ = previous();
      ASTPtr right = term();
      expr = std::make_shared<Binary>(expr, operator_, right);
    }

    return expr;
  }

  ASTPtr term() {
    ASTPtr expr = factor();

    while (match({TokenType::MINUS, TokenType::PLUS})) {
      Token operator_ = previous();
      ASTPtr right = factor();
      expr = std::make_shared<Binary>(expr, operator_, right);
    }

    return expr;
  }

  ASTPtr factor() {
    ASTPtr expr = unary();

    while (match({TokenType::SLASH, TokenType::STAR, TokenType::PERCENT})) {
      Token operator_ = previous();
      ASTPtr right = unary();
      expr = std::make_shared<Binary>(expr, operator_, right);
    }

    return expr;
  }

  ASTPtr unary() {
    if (match({TokenType::BANG, TokenType::MINUS, TokenType::PLUS,
               TokenType::NOT})) {
      Token operator_ = previous();
      ASTPtr right = unary();
      return std::make_shared<Unary>(operator_, right);
    }

    ASTPtr base = call();
    if (!match({TokenType::CARET})) return base;
    Token op = previous();
    return std::make_shared<Binary>(base, op, unary());
  }

  ASTPtr call() {
    ASTPtr expr = primary();

    while (true) {
      if (match({TokenType::LEFT_PAREN})) {
        expr = finishCall(expr);
      } else if (match({TokenType::LEFT_BRACKET})) {
        ASTPtr start = nullptr;
        ASTPtr end = nullptr;

        if (check(TokenType::COLON)) {
          advance();
          if (!check(TokenType::RIGHT_BRACKET)) {
            end = expression();
          }
        } else {
          start = expression();

          if (match({TokenType::COLON})) {
            if (!check(TokenType::RIGHT_BRACKET)) {
              end = expression();
            }
          } else {
            consume(TokenType::RIGHT_BRACKET, "Expected ']' after index");
            expr = std::make_shared<Index>(expr, start);
            continue;
          }
        }

        consume(TokenType::RIGHT_BRACKET, "Expected ']' after slice");
        expr = std::make_shared<Slice>(expr, start, end);
      } else {
        break;
      }
    }

    return expr;
  }

  ASTPtr finishCall(ASTPtr callee) {
    std::vector<ASTPtr> arguments;

    if (!check(TokenType::RIGHT_PAREN)) {
      do {
        arguments.push_back(expression());
      } while (match({TokenType::COMMA}));
    }

    Token paren =
        consume(TokenType::RIGHT_PAREN, "Expected ')' after arguments");
    return std::make_shared<Call>(callee, arguments, paren.line);
  }

  ASTPtr primary() {
    if (match({TokenType::TRUE})) {
      return std::make_shared<Literal>(std::make_shared<Value>(1.0));
    }

    if (match({TokenType::FALSE})) {
      return std::make_shared<Literal>(std::make_shared<Value>(0.0));
    }

    if (match({TokenType::NIL})) {
      return std::make_shared<Literal>(
          std::make_shared<Value>(std::monostate{}));
    }

    if (match({TokenType::NUMBER})) {
      return std::make_shared<Literal>(
          std::make_shared<Value>(previous().number_value));
    }

    if (match({TokenType::STRING})) {
      return std::make_shared<Literal>(
          std::make_shared<Value>(previous().string_value));
    }

    if (match({TokenType::IDENTIFIER})) {
      return std::make_shared<Variable>(previous().lexeme);
    }

    if (match({TokenType::LEFT_PAREN})) {
      ASTPtr expr = expression();
      consume(TokenType::RIGHT_PAREN, "Expected ')' after expression");
      return expr;
    }

    if (match({TokenType::LEFT_BRACKET})) {
      std::vector<ASTPtr> elements;

      if (!check(TokenType::RIGHT_BRACKET)) {
        do {
          if (check(TokenType::RIGHT_BRACKET)) {
            break;
          }
          elements.push_back(expression());
        } while (match({TokenType::COMMA}));
      }

      consume(TokenType::RIGHT_BRACKET, "Expected ']' after list elements");
      return std::make_shared<ListLiteral>(elements);
    }

    if (match({TokenType::FUNCTION})) {
      consume(TokenType::LEFT_PAREN, "Expected '(' after 'function'");

      std::vector<std::string> parameters;
      if (!check(TokenType::RIGHT_PAREN)) {
        do {
          consume(TokenType::IDENTIFIER, "Expected parameter name");
          parameters.push_back(previous().lexeme);
        } while (match({TokenType::COMMA}));
      }

      consume(TokenType::RIGHT_PAREN, "Expected ')' after parameters");

      const int outerLoops = loopDepth;
      loopDepth = 0;
      ++functionDepth;
      ASTPtr body = block();
      --functionDepth;
      loopDepth = outerLoops;

      consume(TokenType::END, "Expected 'end' after function body");
      consume(TokenType::FUNCTION, "Expected 'function' after 'end'");

      return std::make_shared<Function>(parameters, body, nullptr);
    }

    throw RuntimeError("Expected expression", peek().line);
  }

  ASTPtr statement() {
    if (match({TokenType::IF})) return ifStatement();
    if (match({TokenType::WHILE})) return whileStatement();
    if (match({TokenType::FOR})) return forStatement();
    if (match({TokenType::RETURN})) return returnStatement();
    if (!loopDepth && (check(TokenType::BREAK) || check(TokenType::CONTINUE))) {
      throw RuntimeError("Loop control outside loop", peek().line);
    }
    if (match({TokenType::BREAK})) return breakStatement();
    if (match({TokenType::CONTINUE})) return continueStatement();

    return expressionStatement();
  }

  ASTPtr expressionStatement() {
    ASTPtr expr = expression();
    return std::make_shared<ExpressionStmt>(expr);
  }

  ASTPtr ifStatement() {
    ASTPtr result = parseIfWithoutEnd();
    consume(TokenType::END, "Expected 'end' after if statement");
    consume(TokenType::IF, "Expected 'if' after 'end'");
    return result;
  }

  ASTPtr parseIfWithoutEnd() {
    ASTPtr condition = expression();
    consume(TokenType::THEN, "Expected 'then' after if condition");

    ASTPtr thenBranch = block();
    ASTPtr elseBranch = nullptr;

    if (match({TokenType::ELSE})) {
      if (check(TokenType::IF)) {
        advance();
        elseBranch = parseIfWithoutEnd();
      } else {
        elseBranch = block();
      }
    }

    return std::make_shared<If>(condition, thenBranch, elseBranch);
  }

  ASTPtr whileStatement() {
    ASTPtr condition = expression();
    ++loopDepth;
    ASTPtr body = block();
    --loopDepth;

    consume(TokenType::END, "Expected 'end' after while body");
    consume(TokenType::WHILE, "Expected 'while' after 'end'");

    return std::make_shared<While>(condition, body);
  }

  ASTPtr forStatement() {
    Token name = consume(TokenType::IDENTIFIER, "Expected variable name");
    consume(TokenType::IN, "Expected 'in' after for variable");

    ASTPtr iterable = expression();
    ++loopDepth;
    ASTPtr body = block();
    --loopDepth;

    consume(TokenType::END, "Expected 'end' after for body");
    consume(TokenType::FOR, "Expected 'for' after 'end'");

    return std::make_shared<For>(name.lexeme, iterable, body);
  }

  ASTPtr returnStatement() {
    ASTPtr value = nullptr;
    if (!functionDepth) {
      throw RuntimeError("Return outside function", previous().line);
    }
    if (!isAtEnd() && peek().line == previous().line && !check(TokenType::END) &&
        !check(TokenType::ELSE)) {
      value = expression();
    }
    return std::make_shared<Return>(value);
  }

  ASTPtr breakStatement() { return std::make_shared<Break>(); }

  ASTPtr continueStatement() { return std::make_shared<Continue>(); }

  ASTPtr block() {
    std::vector<ASTPtr> statements;

    while (!check(TokenType::END) && !check(TokenType::ELSE) && !isAtEnd()) {
      statements.push_back(statement());
    }

    return std::make_shared<Block>(statements);
  }

 public:
  explicit Parser(std::vector<Token> tokens) : tokens(std::move(tokens)) {}

  std::vector<ASTPtr> parse() {
    std::vector<ASTPtr> statements;

    while (!isAtEnd()) {
      statements.push_back(statement());
    }

    return statements;
  }
};

Interpreter::Interpreter() {
  global_env = std::make_shared<Environment>();
  input_stream = nullptr;
}

Interpreter::~Interpreter() {
  for (auto& reference : global_env->state->closures) {
    if (auto function = reference.lock()) function->closure.reset();
  }
}

void Interpreter::defineNativeFunctions() {}

std::ostream* Interpreter::getCurrentOutput() const { return &std::cout; }

bool Interpreter::interpret(std::istream& input, std::ostream& output) {
  try {
    setInputStream(&input);

    std::string source((std::istreambuf_iterator<char>(input)),
                       std::istreambuf_iterator<char>());

    Lexer lexer(source);
    std::vector<Token> tokens = lexer.scanTokens();

    Parser parser(tokens);
    std::vector<ASTPtr> statements = parser.parse();

    return interpret(statements, output);
  } catch (const RuntimeError& e) {
    std::cerr << "Runtime error at line " << e.getLine() << ": " << e.what()
              << std::endl;
    return false;
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return false;
  }
}

bool Interpreter::interpret(const std::string& source, std::istream& input,
                            std::ostream& output) {
  try {
    setInputStream(&input);

    Lexer lexer(source);
    std::vector<Token> tokens = lexer.scanTokens();

    Parser parser(tokens);
    std::vector<ASTPtr> statements = parser.parse();

    return interpret(statements, output);
  } catch (const RuntimeError& e) {
    std::cerr << "Runtime error at line " << e.getLine() << ": " << e.what()
              << std::endl;
    return false;
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return false;
  }
}

bool Interpreter::interpret(const std::vector<ASTPtr>& statements,
                            std::ostream& output) {
  try {
    struct OutputScope {
      ExecutionState& state;
      std::ostream* previous;
      ~OutputScope() { state.output = previous; }
    } scope{*global_env->state, global_env->state->output};
    global_env->state->output = &output;
    global_env->define("print",
                       std::make_shared<Value>(std::make_shared<FunctionValue>(
                           [](const std::vector<ValuePtr>& args,
                              std::ostream& out) -> ValuePtr {
                             for (const auto& arg : args) {
                               out << value_to_string(*arg);
                             }
                             return std::make_shared<Value>(std::monostate{});
                           },
                           output)));

    global_env->define("println",
                       std::make_shared<Value>(std::make_shared<FunctionValue>(
                           [](const std::vector<ValuePtr>& args,
                              std::ostream& out) -> ValuePtr {
                             for (const auto& arg : args) {
                               out << value_to_string(*arg);
                             }
                             out << "\n";
                             return std::make_shared<Value>(std::monostate{});
                           },
                           output)));

    global_env->define(
        "len",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("len() takes exactly one argument", 0);

              return std::visit(
                  overload{[](const std::string& s) -> ValuePtr {
                             return std::make_shared<Value>(
                                 static_cast<double>(s.length()));
                           },
                           [](const ListType& list) -> ValuePtr {
                             return std::make_shared<Value>(
                                 static_cast<double>(list.size()));
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError(
                                 "len() argument must be string or list", 0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "abs", std::make_shared<Value>(std::make_shared<FunctionValue>(
                   [](const std::vector<ValuePtr>& args,
                      std::ostream&) -> ValuePtr {
                     if (args.size() != 1)
                       throw RuntimeError("abs() takes exactly one argument",
                                          0);

                     return std::visit(
                         overload{[](double d) -> ValuePtr {
                                    return std::make_shared<Value>(std::abs(d));
                                  },
                                  [](const auto&) -> ValuePtr {
                                    throw RuntimeError(
                                        "abs() argument must be a number", 0);
                                  }},
                         *args[0]);
                   },
                   output)));

    global_env->define(
        "ceil",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("ceil() takes exactly one argument", 0);

              return std::visit(
                  overload{[](double d) -> ValuePtr {
                             return std::make_shared<Value>(std::ceil(d));
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError(
                                 "ceil() argument must be a number", 0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "floor",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("floor() takes exactly one argument", 0);

              return std::visit(
                  overload{[](double d) -> ValuePtr {
                             return std::make_shared<Value>(std::floor(d));
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError(
                                 "floor() argument must be a number", 0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "round",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("round() takes exactly one argument", 0);

              return std::visit(
                  overload{
                      [](double d) -> ValuePtr {
                        double integral;
                        const double fraction = std::modf(d, &integral);
                        if (std::abs(fraction) == 0.5 &&
                            std::fmod(integral, 2.0) == 0) {
                          return std::make_shared<Value>(integral);
                        }
                        return std::make_shared<Value>(std::round(d));
                      },
                      [](const auto&) -> ValuePtr {
                        throw RuntimeError("round() argument must be a number",
                                           0);
                      }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "sqrt",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("sqrt() takes exactly one argument", 0);

              return std::visit(
                  overload{[](double d) -> ValuePtr {
                             return std::make_shared<Value>(std::sqrt(d));
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError(
                                 "sqrt() argument must be a number", 0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "rnd", std::make_shared<Value>(std::make_shared<FunctionValue>(
                   [](const std::vector<ValuePtr>& args,
                      std::ostream&) -> ValuePtr {
                     if (args.size() != 1)
                       throw RuntimeError("rnd() takes exactly one argument",
                                          0);

                     return std::visit(
                         overload{[](double d) -> ValuePtr {
                                    int n = checkedInteger(d);
                                    if (n <= 0)
                                      throw RuntimeError(
                                          "rnd() argument must be positive", 0);
                                    static bool seeded = false;
                                    if (!seeded) {
                                      std::srand(std::time(nullptr));
                                      seeded = true;
                                    }
                                    return std::make_shared<Value>(
                                        static_cast<double>(std::rand() % n));
                                  },
                                  [](const auto&) -> ValuePtr {
                                    throw RuntimeError(
                                        "rnd() argument must be a number", 0);
                                  }},
                         *args[0]);
                   },
                   output)));

    global_env->define(
        "parse_num",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("parse_num() takes exactly one argument", 0);

              return std::visit(
                  overload{[](const std::string& s) -> ValuePtr {
                             std::istringstream input(s);
                             double value;
                             if ((input >> value) && std::isfinite(value) &&
                                 (input >> std::ws).eof()) {
                               return std::make_shared<Value>(value);
                             }
                             return std::make_shared<Value>(std::monostate{});
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError(
                                 "parse_num() argument must be a string", 0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "to_string",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("to_string() takes exactly one argument", 0);

              return std::make_shared<Value>(value_to_string(*args[0]));
            },
            output)));

    global_env->define(
        "lower",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("lower() takes exactly one argument", 0);

              return std::visit(
                  overload{[](const std::string& s) -> ValuePtr {
                             std::string result = s;
                             std::transform(result.begin(), result.end(),
                                            result.begin(), [](unsigned char c) {
                                   return std::tolower(c);
                                 });
                             return std::make_shared<Value>(result);
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError(
                                 "lower() argument must be a string", 0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "upper",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("upper() takes exactly one argument", 0);

              return std::visit(
                  overload{[](const std::string& s) -> ValuePtr {
                             std::string result = s;
                             std::transform(result.begin(), result.end(),
                                            result.begin(), [](unsigned char c) {
                                   return std::toupper(c);
                                 });
                             return std::make_shared<Value>(result);
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError(
                                 "upper() argument must be a string", 0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "split",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 2)
                throw RuntimeError("split() takes exactly two arguments", 0);

              std::string str = std::visit(
                  overload{
                      [](const std::string& s) -> std::string { return s; },
                      [](const auto&) -> std::string {
                        throw RuntimeError(
                            "split() first argument must be a string", 0);
                      }},
                  *args[0]);

              std::string delim = std::visit(
                  overload{
                      [](const std::string& s) -> std::string { return s; },
                      [](const auto&) -> std::string {
                        throw RuntimeError(
                            "split() second argument must be a string", 0);
                      }},
                  *args[1]);

              ListType result;
              if (delim.empty()) {
                for (char c : str) {
                  result.push_back(std::make_shared<Value>(std::string(1, c)));
                }
              } else {
                size_t pos = 0;
                while (pos < str.size()) {
                  size_t next = str.find(delim, pos);
                  if (next == std::string::npos) {
                    result.push_back(std::make_shared<Value>(str.substr(pos)));
                    break;
                  }
                  result.push_back(
                      std::make_shared<Value>(str.substr(pos, next - pos)));
                  pos = next + delim.size();
                }
                if (str.size() >= delim.size() &&
                    str.substr(str.size() - delim.size()) == delim) {
                  result.push_back(std::make_shared<Value>(std::string("")));
                }
              }

              return std::make_shared<Value>(result);
            },
            output)));

    global_env->define(
        "join",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 2)
                throw RuntimeError("join() takes exactly two arguments", 0);

              ListType list = std::visit(
                  overload{[](const ListType& l) -> ListType { return l; },
                           [](const auto&) -> ListType {
                             throw RuntimeError(
                                 "join() first argument must be a list", 0);
                           }},
                  *args[0]);

              std::string delim = std::visit(
                  overload{
                      [](const std::string& s) -> std::string { return s; },
                      [](const auto&) -> std::string {
                        throw RuntimeError(
                            "join() second argument must be a string", 0);
                      }},
                  *args[1]);

              std::string result;
              for (size_t i = 0; i < list.size(); ++i) {
                if (i > 0) result += delim;
                result += value_to_string(*list[i]);
              }

              return std::make_shared<Value>(result);
            },
            output)));

    global_env->define(
        "replace",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 3)
                throw RuntimeError("replace() takes exactly three arguments",
                                   0);

              std::string str = std::visit(
                  overload{
                      [](const std::string& s) -> std::string { return s; },
                      [](const auto&) -> std::string {
                        throw RuntimeError(
                            "replace() first argument must be a string", 0);
                      }},
                  *args[0]);

              std::string old_str = std::visit(
                  overload{
                      [](const std::string& s) -> std::string { return s; },
                      [](const auto&) -> std::string {
                        throw RuntimeError(
                            "replace() second argument must be a string", 0);
                      }},
                  *args[1]);

              std::string new_str = std::visit(
                  overload{
                      [](const std::string& s) -> std::string { return s; },
                      [](const auto&) -> std::string {
                        throw RuntimeError(
                            "replace() third argument must be a string", 0);
                      }},
                  *args[2]);

              if (old_str.empty()) return std::make_shared<Value>(str);

              std::string result = str;
              size_t pos = 0;
              while ((pos = result.find(old_str, pos)) != std::string::npos) {
                result.replace(pos, old_str.length(), new_str);
                pos += new_str.length();
              }

              return std::make_shared<Value>(result);
            },
            output)));

    global_env->define(
        "push",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 2)
                throw RuntimeError("push() takes exactly two arguments", 0);

              return std::visit(
                  overload{[&](ListType& list) -> ValuePtr {
                             list.push_back(clone_value(*args[1]));
                             return std::make_shared<Value>(std::monostate{});
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError(
                                 "push() first argument must be a list", 0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "pop",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("pop() takes exactly one argument", 0);

              return std::visit(
                  overload{[](ListType& list) -> ValuePtr {
                             if (list.empty())
                               throw RuntimeError("pop() from empty list", 0);
                             ValuePtr result = clone_value(*list.back());
                             list.pop_back();
                             return result;
                           },
                           [](const auto&) -> ValuePtr {
                             throw RuntimeError("pop() argument must be a list",
                                                0);
                           }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "insert",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 3)
                throw RuntimeError("insert() takes exactly three arguments", 0);

              ListType& list = std::visit(
                  overload{[](ListType& l) -> ListType& { return l; },
                           [](const auto&) -> ListType& {
                             throw RuntimeError(
                                 "insert() first argument must be a list", 0);
                           }},
                  *args[0]);

              int index = std::visit(
                  overload{[](double d) -> int { return checkedInteger(d); },
                           [](const auto&) -> int {
                             throw RuntimeError(
                                 "insert() second argument must be a number",
                                 0);
                           }},
                  *args[1]);

              if (index < 0) index = 0;
              if (index > static_cast<int>(list.size())) index = list.size();

              list.insert(list.begin() + index, clone_value(*args[2]));
              return std::make_shared<Value>(std::monostate{});
            },
            output)));

    global_env->define(
        "remove",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 2)
                throw RuntimeError("remove() takes exactly two arguments", 0);

              ListType& list = std::visit(
                  overload{[](ListType& l) -> ListType& { return l; },
                           [](const auto&) -> ListType& {
                             throw RuntimeError(
                                 "remove() first argument must be a list", 0);
                           }},
                  *args[0]);

              int index = std::visit(
                  overload{[](double d) -> int { return checkedInteger(d); },
                           [](const auto&) -> int {
                             throw RuntimeError(
                                 "remove() second argument must be a number",
                                 0);
                           }},
                  *args[1]);

              if (index < 0 || index >= static_cast<int>(list.size()))
                throw RuntimeError("remove() index out of range", 0);

              ValuePtr result = clone_value(*list[index]);
              list.erase(list.begin() + index);
              return result;
            },
            output)));

    global_env->define(
        "sort",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() != 1)
                throw RuntimeError("sort() takes exactly one argument", 0);

              return std::visit(
                  overload{
                      [](ListType& list) -> ValuePtr {
                        std::stable_sort(
                            list.begin(), list.end(),
                            [](const ValuePtr& a, const ValuePtr& b) {
                              if (a->index() != b->index()) {
                                return a->index() < b->index();
                              }
                              if (auto x = std::get_if<double>(a.get())) {
                                const auto y = std::get<double>(*b);
                                return std::isnan(y) ? !std::isnan(*x) : *x < y;
                              }
                              if (auto x = std::get_if<std::string>(a.get())) {
                                return *x < std::get<std::string>(*b);
                              }
                              return false;
                            });
                        return std::make_shared<Value>(std::monostate{});
                      },
                      [](const auto&) -> ValuePtr {
                        throw RuntimeError("sort() argument must be a list", 0);
                      }},
                  *args[0]);
            },
            output)));

    global_env->define(
        "stacktrace", std::make_shared<Value>(std::make_shared<FunctionValue>(
                          [this](const std::vector<ValuePtr>& args,
                             std::ostream&) -> ValuePtr {
                            if (args.size() != 0)
                              throw RuntimeError(
                                  "stacktrace() takes no arguments", 0);

                            std::string trace;
                            for (const auto& frame : global_env->state->frames) {
                              if (!trace.empty()) trace += " -> ";
                              trace += frame;
                            }
                            return std::make_shared<Value>(std::move(trace));
                          },
                          output)));

    global_env->define(
        "read", std::make_shared<Value>(std::make_shared<FunctionValue>(
                    [&](const std::vector<ValuePtr>& args,
                        std::ostream&) -> ValuePtr {
                      if (args.size() != 0)
                        throw RuntimeError("read() takes no arguments", 0);

                      if (input_stream == nullptr) {
                        throw RuntimeError(
                            "No input stream available for read()", 0);
                      }

                      std::string line;
                      if (std::getline(*input_stream, line)) {
                        return std::make_shared<Value>(line);
                      } else {
                        return std::make_shared<Value>(std::string(""));
                      }
                    },
                    output)));

    global_env->define(
        "range",
        std::make_shared<Value>(std::make_shared<FunctionValue>(
            [](const std::vector<ValuePtr>& args,
               std::ostream&) -> ValuePtr {
              if (args.size() < 1 || args.size() > 3)
                throw RuntimeError("range() takes 1, 2, or 3 arguments", 0);

              double start, end, step;

              if (args.size() == 1) {
                start = 0;
                end = std::visit(
                    overload{[](double d) -> double { return d; },
                             [](const auto&) -> double {
                               throw RuntimeError(
                                   "range() arguments must be numbers", 0);
                             }},
                    *args[0]);
                step = 1;
              } else if (args.size() == 2) {
                start = std::visit(
                    overload{[](double d) -> double { return d; },
                             [](const auto&) -> double {
                               throw RuntimeError(
                                   "range() arguments must be numbers", 0);
                             }},
                    *args[0]);
                end = std::visit(
                    overload{[](double d) -> double { return d; },
                             [](const auto&) -> double {
                               throw RuntimeError(
                                   "range() arguments must be numbers", 0);
                             }},
                    *args[1]);
                step = 1;
              } else {
                start = std::visit(
                    overload{[](double d) -> double { return d; },
                             [](const auto&) -> double {
                               throw RuntimeError(
                                   "range() arguments must be numbers", 0);
                             }},
                    *args[0]);
                end = std::visit(
                    overload{[](double d) -> double { return d; },
                             [](const auto&) -> double {
                               throw RuntimeError(
                                   "range() arguments must be numbers", 0);
                             }},
                    *args[1]);
                step = std::visit(
                    overload{[](double d) -> double { return d; },
                             [](const auto&) -> double {
                               throw RuntimeError(
                                   "range() arguments must be numbers", 0);
                             }},
                    *args[2]);
              }

              if (!std::isfinite(start) || !std::isfinite(end) ||
                  !std::isfinite(step) || step == 0) {
                throw RuntimeError("Invalid range bounds or step", 0);
              }

              ListType result;
              for (double i = start; step > 0 ? i < end : i > end; i += step) {
                if (i + step == i) {
                  throw RuntimeError("Step too small to advance range", 0);
                }
                result.push_back(std::make_shared<Value>(i));
              }

              return std::make_shared<Value>(std::move(result));
            },
            output)));

    for (const auto& stmt : statements) {
      stmt->evaluate(global_env);
    }

    return true;
  } catch (const RuntimeError& e) {
    std::cerr << "Runtime error at line " << e.getLine() << ": " << e.what()
              << std::endl;
    return false;
  } catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return false;
  }
}

bool interpret(std::istream& input, std::ostream& output) {
  Interpreter interpreter;
  return interpreter.interpret(input, output);
}

ValuePtr Interpreter::evaluate(ASTPtr expression, EnvironmentPtr env) {
  return expression->evaluate(env);
}

void Interpreter::execute(ASTPtr statement, EnvironmentPtr env) {
  statement->evaluate(env);
}

void Interpreter::executeBlock(const std::vector<ASTPtr>& statements,
                               EnvironmentPtr env) {
  for (const auto& statement : statements) {
    statement->evaluate(env);
  }
}

}  // namespace interpreter
