#pragma once

#include "interpreter.h"

namespace interpreter {

class Parser {
 private:
  std::vector<Token> tokens;
  int current = 0;

  bool isAtEnd() const;
  Token peek() const;
  Token previous() const;
  bool check(TokenType type) const;
  Token advance();
  bool match(std::initializer_list<TokenType> types);
  Token consume(TokenType type, const std::string& message);
  void synchronize();

  ASTPtr expression();
  ASTPtr assignment();
  ASTPtr logicalOr();
  ASTPtr logicalAnd();
  ASTPtr equality();
  ASTPtr comparison();
  ASTPtr term();
  ASTPtr factor();
  ASTPtr unary();
  ASTPtr call();
  ASTPtr finishCall(ASTPtr callee);
  ASTPtr primary();
  ASTPtr list();
  ASTPtr slice(ASTPtr object);

  ASTPtr statement();
  ASTPtr expressionStatement();
  ASTPtr ifStatement();
  ASTPtr whileStatement();
  ASTPtr forStatement();
  ASTPtr returnStatement();
  ASTPtr breakStatement();
  ASTPtr continueStatement();
  ASTPtr block();
  ASTPtr functionDeclaration();

 public:
  explicit Parser(std::vector<Token> tokens);
  std::vector<ASTPtr> parse();
};

}  // namespace interpreter
