// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// GPXC : analyse lexicale, syntaxique, typage, IR, optimisation et codegen GPX3.
#pragma once

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "gpx/format.hpp"

namespace gpx3 {

struct CompileError {
  Diagnostic diag;
};

// ---------------------------------------------------------------- lexer
enum class Tok {
  Eof, Ident, Int, True, False,
  Fn, Let, Var, If, Else, While, Return,
  IntType, BoolType, VoidType,
  LParen, RParen, LBrace, RBrace, Comma, Colon, Semi, Arrow,
  Assign, Plus, Minus, Star, Slash, Percent, Bang,
  EqEq, BangEq, Lt, Le, Gt, Ge, AndAnd, OrOr
};

struct Token {
  Tok kind = Tok::Eof;
  std::string text;
  int32_t ival = 0;
  Loc loc;
};

inline const char* tokenName(Tok k) {
  switch (k) {
    case Tok::Eof: return "fin de fichier";
    case Tok::Ident: return "identifiant";
    case Tok::Int: return "entier";
    case Tok::True: return "true";
    case Tok::False: return "false";
    case Tok::Fn: return "fn";
    case Tok::Let: return "let";
    case Tok::Var: return "var";
    case Tok::If: return "if";
    case Tok::Else: return "else";
    case Tok::While: return "while";
    case Tok::Return: return "return";
    case Tok::IntType: return "int";
    case Tok::BoolType: return "bool";
    case Tok::VoidType: return "void";
    case Tok::LParen: return "(";
    case Tok::RParen: return ")";
    case Tok::LBrace: return "{";
    case Tok::RBrace: return "}";
    case Tok::Comma: return ",";
    case Tok::Colon: return ":";
    case Tok::Semi: return ";";
    case Tok::Arrow: return "->";
    case Tok::Assign: return "=";
    case Tok::Plus: return "+";
    case Tok::Minus: return "-";
    case Tok::Star: return "*";
    case Tok::Slash: return "/";
    case Tok::Percent: return "%";
    case Tok::Bang: return "!";
    case Tok::EqEq: return "==";
    case Tok::BangEq: return "!=";
    case Tok::Lt: return "<";
    case Tok::Le: return "<=";
    case Tok::Gt: return ">";
    case Tok::Ge: return ">=";
    case Tok::AndAnd: return "&&";
    case Tok::OrOr: return "||";
  }
  return "?";
}

class Lexer {
 public:
  Lexer(const std::string& src, const std::string& file) : src_(src), file_(file) {}

  std::vector<Token> lex() {
    std::vector<Token> out;
    if (src_.size() >= 3 && uint8_t(src_[0]) == 0xEF && uint8_t(src_[1]) == 0xBB &&
        uint8_t(src_[2]) == 0xBF)
      pos_ = 3;
    for (;;) {
      skipSpace();
      Loc loc{line_, col_};
      if (pos_ >= src_.size()) {
        out.push_back({Tok::Eof, "", 0, loc});
        return out;
      }
      char c = src_[pos_];
      if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
        std::string word;
        while (pos_ < src_.size() &&
               (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_')) {
          word += src_[pos_];
          advance();
        }
        Tok k = Tok::Ident;
        if (word == "true") k = Tok::True;
        else if (word == "false") k = Tok::False;
        else if (word == "fn") k = Tok::Fn;
        else if (word == "let") k = Tok::Let;
        else if (word == "var") k = Tok::Var;
        else if (word == "if") k = Tok::If;
        else if (word == "else") k = Tok::Else;
        else if (word == "while") k = Tok::While;
        else if (word == "return") k = Tok::Return;
        else if (word == "int") k = Tok::IntType;
        else if (word == "bool") k = Tok::BoolType;
        else if (word == "void") k = Tok::VoidType;
        out.push_back({k, word, 0, loc});
        continue;
      }
      if (std::isdigit(static_cast<unsigned char>(c))) {
        uint64_t v = 0;
        bool hex = false;
        if (c == '0' && pos_ + 1 < src_.size() && (src_[pos_ + 1] == 'x' || src_[pos_ + 1] == 'X')) {
          hex = true;
          advance();
          advance();
          size_t digits = 0;
          while (pos_ < src_.size() && std::isxdigit(static_cast<unsigned char>(src_[pos_]))) {
            char d = src_[pos_];
            uint64_t x = std::isdigit(static_cast<unsigned char>(d))
                             ? uint64_t(d - '0')
                             : uint64_t(std::tolower(static_cast<unsigned char>(d)) - 'a' + 10);
            v = v * 16 + x;
            if (v > 0x7FFFFFFFu) fail(loc, "entier hors limites (int 32 bits signe)");
            advance();
            ++digits;
          }
          if (digits == 0) fail(loc, "chiffre hexadecimal attendu");
        } else {
          while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            v = v * 10 + uint64_t(src_[pos_] - '0');
            if (v > 0x7FFFFFFFu) fail(loc, "entier hors limites (int 32 bits signe)");
            advance();
          }
        }
        if (pos_ < src_.size() &&
            (std::isalnum(static_cast<unsigned char>(src_[pos_])) || src_[pos_] == '_'))
          fail(loc, "caractere invalide apres un entier");
        (void)hex;
        out.push_back({Tok::Int, "", int32_t(v), loc});
        continue;
      }
      auto nextIs = [&](char next) {
        return pos_ + 1 < src_.size() && src_[pos_ + 1] == next;
      };
      auto single = [&](Tok k, const char* text) {
        advance();
        out.push_back({k, text, 0, loc});
      };
      auto doubled = [&](Tok k, const char* text) {
        advance();
        advance();
        out.push_back({k, text, 0, loc});
      };
      switch (c) {
        case '(': single(Tok::LParen, "("); break;
        case ')': single(Tok::RParen, ")"); break;
        case '{': single(Tok::LBrace, "{"); break;
        case '}': single(Tok::RBrace, "}"); break;
        case ',': single(Tok::Comma, ","); break;
        case ':': single(Tok::Colon, ":"); break;
        case ';': single(Tok::Semi, ";"); break;
        case '+': single(Tok::Plus, "+"); break;
        case '*': single(Tok::Star, "*"); break;
        case '%': single(Tok::Percent, "%"); break;
        case '/': single(Tok::Slash, "/"); break;
        case '-':
          if (nextIs('>')) doubled(Tok::Arrow, "->");
          else single(Tok::Minus, "-");
          break;
        case '=':
          if (nextIs('=')) doubled(Tok::EqEq, "==");
          else single(Tok::Assign, "=");
          break;
        case '!':
          if (nextIs('=')) doubled(Tok::BangEq, "!=");
          else single(Tok::Bang, "!");
          break;
        case '<':
          if (nextIs('=')) doubled(Tok::Le, "<=");
          else single(Tok::Lt, "<");
          break;
        case '>':
          if (nextIs('=')) doubled(Tok::Ge, ">=");
          else single(Tok::Gt, ">");
          break;
        case '&':
          if (!nextIs('&')) fail(loc, "operateur & seul non supporte");
          doubled(Tok::AndAnd, "&&");
          break;
        case '|':
          if (!nextIs('|')) fail(loc, "operateur | seul non supporte");
          doubled(Tok::OrOr, "||");
          break;
        default: fail(loc, std::string("caractere inattendu '") + c + "'"); break;
      }
    }
  }

 private:
  const std::string& src_;
  std::string file_;
  size_t pos_ = 0;
  uint32_t line_ = 1, col_ = 1;

  [[noreturn]] void fail(Loc loc, const std::string& msg) const {
    throw CompileError{{file_, loc, msg}};
  }
  void advance() {
    if (pos_ >= src_.size()) return;
    if (src_[pos_] == '\n') { ++line_; col_ = 1; }
    else if (src_[pos_] == '\t') col_ += 8 - ((col_ - 1) % 8);
    else ++col_;
    ++pos_;
  }
  void skipSpace() {
    for (;;) {
      while (pos_ < src_.size() &&
             (src_[pos_] == ' ' || src_[pos_] == '\t' || src_[pos_] == '\r' || src_[pos_] == '\n'))
        advance();
      if (pos_ + 1 < src_.size() && src_[pos_] == '/' && src_[pos_ + 1] == '/') {
        while (pos_ < src_.size() && src_[pos_] != '\n') advance();
        continue;
      }
      if (pos_ + 1 < src_.size() && src_[pos_] == '/' && src_[pos_ + 1] == '*') {
        Loc start{line_, col_};
        advance();
        advance();
        bool closed = false;
        while (pos_ + 1 < src_.size()) {
          if (src_[pos_] == '*' && src_[pos_ + 1] == '/') {
            advance();
            advance();
            closed = true;
            break;
          }
          advance();
        }
        if (!closed) fail(start, "commentaire /* non termine");
        continue;
      }
      break;
    }
  }
};

// ---------------------------------------------------------------- AST
enum class ExprKind { IntLit, BoolLit, Var, Unary, Binary, Call };
enum class UnOp { Neg, Not };
enum class BinOp { Add, Sub, Mul, Div, Mod, Eq, Ne, Lt, Le, Gt, Ge, And, Or };

struct Expr {
  ExprKind kind = ExprKind::IntLit;
  Loc loc;
  int32_t ival = 0;
  UnOp unop = UnOp::Neg;
  BinOp binop = BinOp::Add;
  std::string name;
  std::unique_ptr<Expr> a, b;
  std::vector<std::unique_ptr<Expr>> args;
  Type type = Type::Void;
  int slot = -1;
  int callFunc = -1;
  int builtin = -1;
};

enum class StmtKind { Let, Assign, ExprStmt, If, While, Return, Block };

struct Stmt {
  StmtKind kind = StmtKind::Block;
  Loc loc;
  bool isVar = false;
  bool hasType = false;
  bool alwaysReturns = false;
  std::string name;
  Type declType = Type::Void;
  int slot = -1;
  std::unique_ptr<Expr> expr;  // init, valeur, condition ou retour
  std::unique_ptr<Stmt> thenS, elseS;
  std::vector<std::unique_ptr<Stmt>> stmts;
};

struct Param {
  std::string name;
  Type type = Type::Int;
  Loc loc;
};

struct FunctionAst {
  std::string name;
  Loc loc;
  std::vector<Param> params;
  Type retType = Type::Void;
  std::unique_ptr<Stmt> body;
  int localCount = 0;
};

struct Ast {
  std::vector<std::unique_ptr<FunctionAst>> functions;
};

// ---------------------------------------------------------------- parser
class Parser {
 public:
  Parser(std::vector<Token> tokens, const std::string& file)
      : toks_(std::move(tokens)), file_(file) {}

  Ast parse() {
    Ast ast;
    while (peek().kind != Tok::Eof) {
      if (peek().kind != Tok::Fn)
        fail(peek().loc, std::string("declaration attendue, trouve ") + tokenName(peek().kind));
      ast.functions.push_back(parseFunction());
    }
    if (ast.functions.empty()) fail(peek().loc, "aucune fonction declaree");
    return ast;
  }

 private:
  std::vector<Token> toks_;
  std::string file_;
  size_t at_ = 0;

  const Token& peek(size_t off = 0) const {
    size_t i = at_ + off;
    return i < toks_.size() ? toks_[i] : toks_.back();
  }
  const Token& take() {
    const Token& t = peek();
    if (at_ < toks_.size() - 1) ++at_;
    return t;
  }
  bool match(Tok k) {
    if (peek().kind != k) return false;
    take();
    return true;
  }
  const Token& expect(Tok k, const char* what) {
    if (peek().kind != k)
      fail(peek().loc, std::string(what) + " attendu, trouve " + tokenName(peek().kind));
    return take();
  }
  [[noreturn]] void fail(Loc loc, const std::string& msg) const {
    throw CompileError{{file_, loc, msg}};
  }
  Type parseType(bool allowVoid) {
    const Token& t = take();
    if (t.kind == Tok::IntType) return Type::Int;
    if (t.kind == Tok::BoolType) return Type::Bool;
    if (t.kind == Tok::VoidType) {
      if (!allowVoid) fail(t.loc, "type void interdit ici");
      return Type::Void;
    }
    fail(t.loc, std::string("type attendu, trouve ") + tokenName(t.kind));
  }
  std::unique_ptr<Expr> makeBinary(BinOp op, Loc loc, std::unique_ptr<Expr> a,
                                   std::unique_ptr<Expr> b) {
    auto e = std::make_unique<Expr>();
    e->kind = ExprKind::Binary;
    e->loc = loc;
    e->binop = op;
    e->a = std::move(a);
    e->b = std::move(b);
    return e;
  }
  std::unique_ptr<FunctionAst> parseFunction() {
    auto fn = std::make_unique<FunctionAst>();
    expect(Tok::Fn, "'fn'");
    const Token& name = expect(Tok::Ident, "nom de fonction");
    fn->name = name.text;
    fn->loc = name.loc;
    expect(Tok::LParen, "'('");
    if (peek().kind != Tok::RParen) {
      for (;;) {
        Param p;
        const Token& pn = expect(Tok::Ident, "nom de parametre");
        p.name = pn.text;
        p.loc = pn.loc;
        expect(Tok::Colon, "':'");
        p.type = parseType(false);
        fn->params.push_back(p);
        if (!match(Tok::Comma)) break;
      }
    }
    expect(Tok::RParen, "')'");
    if (match(Tok::Arrow)) fn->retType = parseType(true);
    else fn->retType = Type::Void;
    fn->body = parseBlock();
    return fn;
  }
  std::unique_ptr<Stmt> parseBlock() {
    auto b = std::make_unique<Stmt>();
    b->kind = StmtKind::Block;
    b->loc = expect(Tok::LBrace, "'{'").loc;
    while (peek().kind != Tok::RBrace) {
      if (peek().kind == Tok::Eof) fail(peek().loc, "'}' attendu");
      b->stmts.push_back(parseStmt());
    }
    expect(Tok::RBrace, "'}'");
    return b;
  }
  std::unique_ptr<Stmt> parseStmt() {
    const Token& t = peek();
    if (t.kind == Tok::Let || t.kind == Tok::Var) {
      auto s = std::make_unique<Stmt>();
      s->kind = StmtKind::Let;
      s->isVar = t.kind == Tok::Var;
      s->loc = take().loc;
      s->name = expect(Tok::Ident, "nom de variable").text;
      if (match(Tok::Colon)) {
        s->hasType = true;
        s->declType = parseType(false);
      }
      expect(Tok::Assign, "'='");
      s->expr = parseExpr();
      expect(Tok::Semi, "';'");
      return s;
    }
    if (t.kind == Tok::If) {
      auto s = std::make_unique<Stmt>();
      s->kind = StmtKind::If;
      s->loc = take().loc;
      expect(Tok::LParen, "'('");
      s->expr = parseExpr();
      expect(Tok::RParen, "')'");
      s->thenS = parseBlock();
      if (match(Tok::Else)) {
        if (peek().kind == Tok::If) s->elseS = parseStmt();
        else s->elseS = parseBlock();
      }
      return s;
    }
    if (t.kind == Tok::While) {
      auto s = std::make_unique<Stmt>();
      s->kind = StmtKind::While;
      s->loc = take().loc;
      expect(Tok::LParen, "'('");
      s->expr = parseExpr();
      expect(Tok::RParen, "')'");
      s->thenS = parseBlock();
      return s;
    }
    if (t.kind == Tok::Return) {
      auto s = std::make_unique<Stmt>();
      s->kind = StmtKind::Return;
      s->loc = take().loc;
      if (peek().kind != Tok::Semi) s->expr = parseExpr();
      expect(Tok::Semi, "';'");
      return s;
    }
    if (t.kind == Tok::LBrace) return parseBlock();
    if (t.kind == Tok::Ident && peek(1).kind == Tok::Assign) {
      auto s = std::make_unique<Stmt>();
      s->kind = StmtKind::Assign;
      s->loc = t.loc;
      s->name = take().text;
      take();
      s->expr = parseExpr();
      expect(Tok::Semi, "';'");
      return s;
    }
    auto s = std::make_unique<Stmt>();
    s->kind = StmtKind::ExprStmt;
    s->loc = t.loc;
    s->expr = parseExpr();
    expect(Tok::Semi, "';'");
    return s;
  }
  std::unique_ptr<Expr> parseExpr() { return parseOr(); }
  std::unique_ptr<Expr> parseOr() {
    auto e = parseAnd();
    while (peek().kind == Tok::OrOr) {
      Loc loc = take().loc;
      e = makeBinary(BinOp::Or, loc, std::move(e), parseAnd());
    }
    return e;
  }
  std::unique_ptr<Expr> parseAnd() {
    auto e = parseEquality();
    while (peek().kind == Tok::AndAnd) {
      Loc loc = take().loc;
      e = makeBinary(BinOp::And, loc, std::move(e), parseEquality());
    }
    return e;
  }
  std::unique_ptr<Expr> parseEquality() {
    auto e = parseComparison();
    for (;;) {
      BinOp op;
      if (peek().kind == Tok::EqEq) op = BinOp::Eq;
      else if (peek().kind == Tok::BangEq) op = BinOp::Ne;
      else break;
      Loc loc = take().loc;
      e = makeBinary(op, loc, std::move(e), parseComparison());
    }
    return e;
  }
  std::unique_ptr<Expr> parseComparison() {
    auto e = parseAdd();
    for (;;) {
      BinOp op;
      if (peek().kind == Tok::Lt) op = BinOp::Lt;
      else if (peek().kind == Tok::Le) op = BinOp::Le;
      else if (peek().kind == Tok::Gt) op = BinOp::Gt;
      else if (peek().kind == Tok::Ge) op = BinOp::Ge;
      else break;
      Loc loc = take().loc;
      e = makeBinary(op, loc, std::move(e), parseAdd());
    }
    return e;
  }
  std::unique_ptr<Expr> parseAdd() {
    auto e = parseMul();
    for (;;) {
      BinOp op;
      if (peek().kind == Tok::Plus) op = BinOp::Add;
      else if (peek().kind == Tok::Minus) op = BinOp::Sub;
      else break;
      Loc loc = take().loc;
      e = makeBinary(op, loc, std::move(e), parseMul());
    }
    return e;
  }
  std::unique_ptr<Expr> parseMul() {
    auto e = parseUnary();
    for (;;) {
      BinOp op;
      if (peek().kind == Tok::Star) op = BinOp::Mul;
      else if (peek().kind == Tok::Slash) op = BinOp::Div;
      else if (peek().kind == Tok::Percent) op = BinOp::Mod;
      else break;
      Loc loc = take().loc;
      e = makeBinary(op, loc, std::move(e), parseUnary());
    }
    return e;
  }
  std::unique_ptr<Expr> parseUnary() {
    if (peek().kind == Tok::Minus || peek().kind == Tok::Bang) {
      auto e = std::make_unique<Expr>();
      e->kind = ExprKind::Unary;
      const Token& t = take();
      e->loc = t.loc;
      e->unop = t.kind == Tok::Minus ? UnOp::Neg : UnOp::Not;
      e->a = parseUnary();
      return e;
    }
    return parsePrimary();
  }
  std::unique_ptr<Expr> parsePrimary() {
    const Token& t = peek();
    if (t.kind == Tok::Int) {
      auto e = std::make_unique<Expr>();
      e->kind = ExprKind::IntLit;
      e->loc = take().loc;
      e->ival = t.ival;
      return e;
    }
    if (t.kind == Tok::True || t.kind == Tok::False) {
      auto e = std::make_unique<Expr>();
      e->kind = ExprKind::BoolLit;
      e->loc = take().loc;
      e->ival = t.kind == Tok::True ? 1 : 0;
      return e;
    }
    if (t.kind == Tok::Ident) {
      auto e = std::make_unique<Expr>();
      e->loc = take().loc;
      e->name = t.text;
      if (match(Tok::LParen)) {
        e->kind = ExprKind::Call;
        if (peek().kind != Tok::RParen) {
          for (;;) {
            e->args.push_back(parseExpr());
            if (!match(Tok::Comma)) break;
          }
        }
        expect(Tok::RParen, "')'");
      } else {
        e->kind = ExprKind::Var;
      }
      return e;
    }
    if (match(Tok::LParen)) {
      auto e = parseExpr();
      expect(Tok::RParen, "')'");
      return e;
    }
    fail(t.loc, std::string("expression attendue, trouve ") + tokenName(t.kind));
  }
};

// ---------------------------------------------------------------- typecheck
class Checker {
 public:
  Checker(const Ast& ast, const std::string& file, std::vector<Diagnostic>& diags)
      : ast_(ast), file_(file), diags_(diags) {}

  bool run() {
    for (size_t i = 0; i < ast_.functions.size(); ++i) {
      const FunctionAst& f = *ast_.functions[i];
      if (builtinId(f.name) >= 0) {
        error(f.loc, "le nom '" + f.name + "' est reserve a une primitive");
        continue;
      }
      auto it = funcs_.find(f.name);
      if (it != funcs_.end()) {
        error(f.loc, "fonction deja definie : " + f.name);
        continue;
      }
      funcs_[f.name] = int(i);
    }
    auto mit = funcs_.find("main");
    if (mit == funcs_.end()) {
      error(Loc{1, 1}, "fonction main manquante");
    } else {
      const FunctionAst& main = *ast_.functions[size_t(mit->second)];
      if (!main.params.empty()) error(main.loc, "main ne doit pas avoir de parametre");
      if (main.retType != Type::Int) error(main.loc, "main doit retourner int");
    }
    for (const auto& f : ast_.functions) checkFunction(*f);
    return diags_.empty();
  }

 private:
  struct Var {
    int slot = 0;
    Type type = Type::Int;
    bool mutable_ = false;
  };
  const Ast& ast_;
  std::string file_;
  std::vector<Diagnostic>& diags_;
  std::unordered_map<std::string, int> funcs_;
  std::vector<std::unordered_map<std::string, Var>> scopes_;
  FunctionAst* fn_ = nullptr;
  int nextSlot_ = 0;

  void error(Loc loc, const std::string& msg) { diags_.push_back({file_, loc, msg}); }

  Var* lookup(const std::string& name) {
    for (size_t i = scopes_.size(); i > 0; --i) {
      auto it = scopes_[i - 1].find(name);
      if (it != scopes_[i - 1].end()) return &it->second;
    }
    return nullptr;
  }

  Var declare(const std::string& name, Type type, bool mutable_, Loc loc) {
    Var v{nextSlot_++, type, mutable_};
    auto& scope = scopes_.back();
    if (scope.count(name)) error(loc, "variable deja declaree dans ce bloc : " + name);
    else scope[name] = v;
    return v;
  }

  bool isValue(Type t) const { return t == Type::Int || t == Type::Bool; }

  void checkFunction(FunctionAst& f) {
    fn_ = &f;
    nextSlot_ = 0;
    scopes_.clear();
    scopes_.push_back({});
    for (const Param& p : f.params) {
      if (scopes_.back().find(p.name) != scopes_.back().end()) {
        error(p.loc, "parametre en double : " + p.name);
        continue;
      }
      scopes_.back()[p.name] = Var{nextSlot_++, p.type, true};
    }
    bool ret = checkStmt(*f.body);
    if (f.retType != Type::Void && !ret)
      error(f.loc, "tous les chemins de " + f.name + " doivent retourner une valeur");
    f.localCount = nextSlot_;
  }

  bool checkStmt(Stmt& s) {
    switch (s.kind) {
      case StmtKind::Let: {
        Type init = checkExpr(*s.expr);
        Type finalType = s.hasType ? s.declType : init;
        if (s.hasType && init != s.declType)
          error(s.loc, "type incompatible pour " + s.name + " : " + typeName(s.declType) +
                           " attendu, " + typeName(init) + " trouve");
        if (!isValue(init)) error(s.loc, "initialisation sans valeur pour " + s.name);
        if (!isValue(finalType)) {
          error(s.loc, "type void interdit pour une variable");
          finalType = Type::Int;
        }
        Var v = declare(s.name, finalType, s.isVar, s.loc);
        s.slot = v.slot;
        s.declType = finalType;
        s.alwaysReturns = false;
        return false;
      }
      case StmtKind::Assign: {
        Var* v = lookup(s.name);
        Type actual = checkExpr(*s.expr);
        if (!v) {
          error(s.loc, "variable non declaree : " + s.name);
          return false;
        }
        if (!v->mutable_) error(s.loc, "variable non modifiable (let) : " + s.name);
        if (actual != v->type)
          error(s.loc, "type incompatible pour l'affectation de " + s.name + " : " +
                           typeName(v->type) + " attendu, " + typeName(actual) + " trouve");
        s.slot = v->slot;
        s.declType = v->type;
        s.alwaysReturns = false;
        return false;
      }
      case StmtKind::ExprStmt:
        checkExpr(*s.expr);
        s.alwaysReturns = false;
        return false;
      case StmtKind::If: {
        Type cond = checkExpr(*s.expr);
        if (cond != Type::Bool) error(s.loc, "condition if de type bool attendue");
        bool thenRet = checkStmt(*s.thenS);
        bool elseRet = false;
        if (s.elseS) elseRet = checkStmt(*s.elseS);
        s.alwaysReturns = thenRet && s.elseS && elseRet;
        return s.alwaysReturns;
      }
      case StmtKind::While: {
        Type cond = checkExpr(*s.expr);
        if (cond != Type::Bool) error(s.loc, "condition while de type bool attendue");
        checkStmt(*s.thenS);
        s.alwaysReturns = false;
        return false;
      }
      case StmtKind::Return: {
        if (fn_->retType == Type::Void) {
          if (s.expr) {
            checkExpr(*s.expr);
            error(s.loc, "une fonction void ne retourne pas de valeur");
          }
        } else if (!s.expr) {
          error(s.loc, "valeur de retour attendue");
        } else {
          Type actual = checkExpr(*s.expr);
          if (actual != fn_->retType)
            error(s.loc, "type de retour incompatible : " + std::string(typeName(fn_->retType)) +
                             " attendu, " + typeName(actual) + " trouve");
        }
        s.alwaysReturns = true;
        return true;
      }
      case StmtKind::Block: {
        scopes_.push_back({});
        bool ret = false;
        for (auto& st : s.stmts) {
          if (checkStmt(*st)) ret = true;
        }
        scopes_.pop_back();
        s.alwaysReturns = ret;
        return ret;
      }
    }
    return false;
  }

  Type checkExpr(Expr& e) {
    switch (e.kind) {
      case ExprKind::IntLit:
        e.type = Type::Int;
        return e.type;
      case ExprKind::BoolLit:
        e.type = Type::Bool;
        return e.type;
      case ExprKind::Var: {
        Var* v = lookup(e.name);
        if (!v) {
          error(e.loc, "variable non declaree : " + e.name);
          e.type = Type::Void;
          return e.type;
        }
        e.slot = v->slot;
        e.type = v->type;
        return e.type;
      }
      case ExprKind::Unary: {
        Type t = checkExpr(*e.a);
        if (e.unop == UnOp::Neg) {
          if (t != Type::Int) error(e.loc, "operateur - applique a un int attendu");
          e.type = Type::Int;
        } else {
          if (t != Type::Bool) error(e.loc, "operateur ! applique a un bool attendu");
          e.type = Type::Bool;
        }
        return e.type;
      }
      case ExprKind::Binary: {
        Type a = checkExpr(*e.a);
        Type b = checkExpr(*e.b);
        switch (e.binop) {
          case BinOp::Add:
          case BinOp::Sub:
          case BinOp::Mul:
          case BinOp::Div:
          case BinOp::Mod:
            if (a != Type::Int || b != Type::Int)
              error(e.loc, "operateur arithmetique sur int attendu");
            e.type = Type::Int;
            break;
          case BinOp::Lt:
          case BinOp::Le:
          case BinOp::Gt:
          case BinOp::Ge:
            if (a != Type::Int || b != Type::Int)
              error(e.loc, "comparaison sur int attendue");
            e.type = Type::Bool;
            break;
          case BinOp::Eq:
          case BinOp::Ne:
            if (!isValue(a) || a != b)
              error(e.loc, "types incompatibles pour la comparaison");
            e.type = Type::Bool;
            break;
          case BinOp::And:
          case BinOp::Or:
            if (a != Type::Bool || b != Type::Bool)
              error(e.loc, "operateur logique sur bool attendu");
            e.type = Type::Bool;
            break;
        }
        return e.type;
      }
      case ExprKind::Call: {
        int bid = builtinId(e.name);
        if (bid >= 0) {
          const BuiltinInfo& info = builtinInfo(uint32_t(bid));
          e.builtin = bid;
          if (e.args.size() != info.argc)
            error(e.loc, "primitive " + e.name + " : " + std::to_string(info.argc) +
                             " argument(s) attendu(s), " + std::to_string(e.args.size()) +
                             " trouve(s)");
          for (size_t i = 0; i < e.args.size(); ++i) {
            Type actual = checkExpr(*e.args[i]);
            if (i < info.argc && actual != info.params[i])
              error(e.args[i]->loc, "argument " + std::to_string(i + 1) + " de " + e.name +
                                        " : " + typeName(info.params[i]) + " attendu, " +
                                        typeName(actual) + " trouve");
          }
          e.type = info.ret;
          return e.type;
        }
        auto it = funcs_.find(e.name);
        if (it == funcs_.end()) {
          error(e.loc, "fonction inconnue : " + e.name);
          for (auto& arg : e.args) checkExpr(*arg);
          e.type = Type::Void;
          return e.type;
        }
        const FunctionAst& target = *ast_.functions[size_t(it->second)];
        e.callFunc = it->second;
        if (e.args.size() != target.params.size())
          error(e.loc, "fonction " + e.name + " : " + std::to_string(target.params.size()) +
                           " argument(s) attendu(s), " + std::to_string(e.args.size()) +
                           " trouve(s)");
        for (size_t i = 0; i < e.args.size(); ++i) {
          Type actual = checkExpr(*e.args[i]);
          if (i < target.params.size() && actual != target.params[i].type)
            error(e.args[i]->loc, "argument " + std::to_string(i + 1) + " de " + e.name +
                                      " : " + typeName(target.params[i].type) + " attendu, " +
                                      typeName(actual) + " trouve");
        }
        e.type = target.retType;
        return e.type;
      }
    }
    return Type::Void;
  }
};

// ---------------------------------------------------------------- constant folding
inline void foldLiteral(Expr& e, ExprKind kind, int32_t value, Type type) {
  e.kind = kind;
  e.ival = value;
  e.type = type;
  e.name.clear();
  e.a.reset();
  e.b.reset();
  e.args.clear();
  e.slot = -1;
  e.callFunc = -1;
  e.builtin = -1;
}

inline bool binaryLiteral(Op op, int32_t a, int32_t b, int32_t& out) {
  uint32_t ua = uint32_t(a), ub = uint32_t(b);
  auto fromU = [&](uint32_t u) {
    std::memcpy(&out, &u, 4);
    return true;
  };
  switch (op) {
    case Op::Add: return fromU(ua + ub);
    case Op::Sub: return fromU(ua - ub);
    case Op::Mul: return fromU(ua * ub);
    case Op::Div: {
      if (b == 0) return false;
      int64_t q = int64_t(a) / int64_t(b);
      return fromU(uint32_t(q));
    }
    case Op::Mod: {
      if (b == 0) return false;
      int64_t r = int64_t(a) % int64_t(b);
      return fromU(uint32_t(r));
    }
    case Op::Eq: out = a == b ? 1 : 0; return true;
    case Op::Ne: out = a != b ? 1 : 0; return true;
    case Op::Lt: out = a < b ? 1 : 0; return true;
    case Op::Le: out = a <= b ? 1 : 0; return true;
    case Op::Gt: out = a > b ? 1 : 0; return true;
    case Op::Ge: out = a >= b ? 1 : 0; return true;
    default: return false;
  }
}

inline bool foldBinaryOp(BinOp op, Op& out) {
  switch (op) {
    case BinOp::Add: out = Op::Add; return true;
    case BinOp::Sub: out = Op::Sub; return true;
    case BinOp::Mul: out = Op::Mul; return true;
    case BinOp::Div: out = Op::Div; return true;
    case BinOp::Mod: out = Op::Mod; return true;
    case BinOp::Eq: out = Op::Eq; return true;
    case BinOp::Ne: out = Op::Ne; return true;
    case BinOp::Lt: out = Op::Lt; return true;
    case BinOp::Le: out = Op::Le; return true;
    case BinOp::Gt: out = Op::Gt; return true;
    case BinOp::Ge: out = Op::Ge; return true;
    default: return false;
  }
}

inline bool isLiteral(const Expr& e) {
  return e.kind == ExprKind::IntLit || e.kind == ExprKind::BoolLit;
}

inline void foldExpr(std::unique_ptr<Expr>& ep, const std::string& file,
                     std::vector<Diagnostic>& diags) {
  Expr& e = *ep;
  if (e.a) foldExpr(e.a, file, diags);
  if (e.b) foldExpr(e.b, file, diags);
  for (auto& arg : e.args) foldExpr(arg, file, diags);
  if (e.kind == ExprKind::Unary && isLiteral(*e.a)) {
    int32_t v = 0;
    if (e.unop == UnOp::Neg) {
      uint32_t u = uint32_t(0) - uint32_t(e.a->ival);
      std::memcpy(&v, &u, 4);
      foldLiteral(e, ExprKind::IntLit, v, Type::Int);
    } else {
      v = e.a->ival == 0 ? 1 : 0;
      foldLiteral(e, ExprKind::BoolLit, v, Type::Bool);
    }
    return;
  }
  if (e.kind == ExprKind::Binary && isLiteral(*e.a) && isLiteral(*e.b)) {
    if (e.binop == BinOp::And || e.binop == BinOp::Or) {
      int32_t v = e.binop == BinOp::And ? (e.a->ival && e.b->ival ? 1 : 0)
                                        : (e.a->ival || e.b->ival ? 1 : 0);
      foldLiteral(e, ExprKind::BoolLit, v, Type::Bool);
      return;
    }
    Op op;
    if (!foldBinaryOp(e.binop, op)) return;
    int32_t v = 0;
    if (!binaryLiteral(op, e.a->ival, e.b->ival, v)) {
      if (e.binop == BinOp::Div || e.binop == BinOp::Mod)
        diags.push_back({file, e.loc, "division ou modulo par zero constant"});
      return;
    }
    if (e.type == Type::Bool) foldLiteral(e, ExprKind::BoolLit, v, Type::Bool);
    else foldLiteral(e, ExprKind::IntLit, v, Type::Int);
  }
}

inline void foldStmt(Stmt& s, const std::string& file, std::vector<Diagnostic>& diags) {
  if (s.expr) foldExpr(s.expr, file, diags);
  if (s.thenS) foldStmt(*s.thenS, file, diags);
  if (s.elseS) foldStmt(*s.elseS, file, diags);
  for (auto& st : s.stmts) foldStmt(*st, file, diags);
}

// ---------------------------------------------------------------- IR / codegen
class Emitter {
 public:
  Emitter(Program& p, FunctionAst& fn) : p_(p), fn_(fn), base_(uint32_t(p.code.size())) {}

  void compile() {
    compileStmt(*fn_.body);
    if (fn_.retType == Type::Void) emit(Op::Ret, 0, fn_.loc);
  }

  uint32_t codeStart() const { return base_; }
  uint32_t codeCount() const { return uint32_t(p_.code.size()) - base_; }

 private:
  Program& p_;
  FunctionAst& fn_;
  uint32_t base_;

  uint32_t emit(Op op, int32_t arg, Loc loc) {
    Instr in;
    in.op = op;
    in.arg = arg;
    in.loc = loc;
    p_.code.push_back(in);
    return uint32_t(p_.code.size() - 1);
  }
  void patch(uint32_t at, uint32_t target) { p_.code[at].arg = int32_t(target); }
  void compileExpr(const Expr& e) {
    switch (e.kind) {
      case ExprKind::IntLit:
      case ExprKind::BoolLit:
        emit(Op::PushI32, e.ival, e.loc);
        break;
      case ExprKind::Var:
        emit(Op::LoadLocal, e.slot, e.loc);
        break;
      case ExprKind::Unary:
        compileExpr(*e.a);
        emit(e.unop == UnOp::Neg ? Op::Neg : Op::Not, 0, e.loc);
        break;
      case ExprKind::Binary: {
        if (e.binop == BinOp::And) {
          compileExpr(*e.a);
          uint32_t jz = emit(Op::Jz, 0, e.loc);
          compileExpr(*e.b);
          uint32_t jmp = emit(Op::Jmp, 0, e.loc);
          patch(jz, uint32_t(p_.code.size()));
          emit(Op::PushI32, 0, e.loc);
          patch(jmp, uint32_t(p_.code.size()));
          break;
        }
        if (e.binop == BinOp::Or) {
          compileExpr(*e.a);
          uint32_t jnz = emit(Op::Jnz, 0, e.loc);
          compileExpr(*e.b);
          uint32_t jmp = emit(Op::Jmp, 0, e.loc);
          patch(jnz, uint32_t(p_.code.size()));
          emit(Op::PushI32, 1, e.loc);
          patch(jmp, uint32_t(p_.code.size()));
          break;
        }
        compileExpr(*e.a);
        compileExpr(*e.b);
        Op op = Op::Add;
        if (!foldBinaryOp(e.binop, op)) {
          emit(Op::Nop, 0, e.loc);
          break;
        }
        emit(op, 0, e.loc);
        break;
      }
      case ExprKind::Call:
        for (const auto& arg : e.args) compileExpr(*arg);
        if (e.builtin >= 0) emit(Op::Builtin, e.builtin, e.loc);
        else emit(Op::Call, e.callFunc, e.loc);
        break;
    }
  }
  void compileStmt(const Stmt& s) {
    switch (s.kind) {
      case StmtKind::Let:
      case StmtKind::Assign:
        compileExpr(*s.expr);
        emit(Op::StoreLocal, s.slot, s.loc);
        break;
      case StmtKind::ExprStmt:
        compileExpr(*s.expr);
        if (s.expr->type != Type::Void) emit(Op::Pop, 0, s.loc);
        break;
      case StmtKind::If: {
        compileExpr(*s.expr);
        uint32_t jz = emit(Op::Jz, 0, s.loc);
        compileStmt(*s.thenS);
        if (s.elseS) {
          if (s.thenS->alwaysReturns) {
            patch(jz, uint32_t(p_.code.size()));
            compileStmt(*s.elseS);
          } else {
            uint32_t jmp = emit(Op::Jmp, 0, s.loc);
            patch(jz, uint32_t(p_.code.size()));
            compileStmt(*s.elseS);
            patch(jmp, uint32_t(p_.code.size()));
          }
        } else {
          patch(jz, uint32_t(p_.code.size()));
        }
        break;
      }
      case StmtKind::While: {
        uint32_t start = uint32_t(p_.code.size());
        compileExpr(*s.expr);
        uint32_t jz = emit(Op::Jz, 0, s.loc);
        compileStmt(*s.thenS);
        emit(Op::Jmp, int32_t(start), s.loc);
        patch(jz, uint32_t(p_.code.size()));
        break;
      }
      case StmtKind::Return:
        if (s.expr) compileExpr(*s.expr);
        emit(Op::Ret, 0, s.loc);
        break;
      case StmtKind::Block:
        for (const auto& st : s.stmts) compileStmt(*st);
        break;
    }
  }
};

// ---------------------------------------------------------------- IR optimizer
inline bool optimizePeephole(std::vector<Instr>& code) {
  size_t n = code.size();
  if (n < 2) return false;
  std::vector<bool> target(n, false);
  for (const Instr& in : code)
    if ((in.op == Op::Jmp || in.op == Op::Jz || in.op == Op::Jnz) && in.arg >= 0 &&
        size_t(in.arg) < n)
      target[size_t(in.arg)] = true;
  std::vector<bool> removed(n, false);
  bool changed = false;
  for (size_t i = 0; i < n; ++i) {
    if (removed[i]) continue;
    if (code[i].op == Op::Jmp && code[i].arg == int32_t(i + 1)) {
      removed[i] = true;
      changed = true;
      continue;
    }
    if (i + 1 < n && !removed[i + 1] && !target[i + 1]) {
      if (code[i].op == Op::PushI32 &&
          (code[i + 1].op == Op::Neg || code[i + 1].op == Op::Not)) {
        int32_t v = 0;
        if (code[i + 1].op == Op::Neg) v = fromBits(uint32_t(0) - uint32_t(code[i].arg));
        else v = code[i].arg == 0 ? 1 : 0;
        code[i].arg = v;
        code[i].loc = code[i + 1].loc;
        removed[i + 1] = true;
        changed = true;
        ++i;
        continue;
      }
      if (code[i].op == Op::PushI32 && code[i + 1].op == Op::Pop) {
        removed[i] = true;
        removed[i + 1] = true;
        changed = true;
        ++i;
        continue;
      }
    }
    if (i + 2 < n && !removed[i + 1] && !removed[i + 2] && !target[i + 1] && !target[i + 2]) {
      if (code[i].op == Op::PushI32 && code[i + 1].op == Op::PushI32 &&
          isBinaryOp(code[i + 2].op)) {
        int32_t v = 0;
        if (binaryLiteral(code[i + 2].op, code[i].arg, code[i + 1].arg, v)) {
          code[i].arg = v;
          code[i].loc = code[i + 2].loc;
          removed[i + 1] = true;
          removed[i + 2] = true;
          changed = true;
          i += 2;
          continue;
        }
      }
      if (code[i + 1].op == Op::PushI32) {
        bool identity = false;
        int32_t c = code[i + 1].arg;
        Op op = code[i + 2].op;
        if ((op == Op::Add || op == Op::Sub) && c == 0) identity = true;
        if ((op == Op::Mul || op == Op::Div) && c == 1) identity = true;
        if (identity) {
          removed[i + 1] = true;
          removed[i + 2] = true;
          changed = true;
          i += 2;
          continue;
        }
      }
    }
  }
  if (!changed) return false;
  std::vector<size_t> map(n + 1, 0);
  std::vector<Instr> out;
  out.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    map[i] = out.size();
    if (!removed[i]) out.push_back(code[i]);
  }
  map[n] = out.size();
  for (Instr& in : out) {
    if (in.op == Op::Jmp || in.op == Op::Jz || in.op == Op::Jnz) {
      if (in.arg >= 0 && size_t(in.arg) <= n) in.arg = int32_t(map[size_t(in.arg)]);
    }
  }
  code.swap(out);
  return true;
}

inline bool optimizeUnreachable(std::vector<Instr>& code) {
  size_t n = code.size();
  if (n == 0) return false;
  std::vector<bool> reach(n, false);
  std::vector<size_t> work;
  work.push_back(0);
  reach[0] = true;
  while (!work.empty()) {
    size_t i = work.back();
    work.pop_back();
    auto add = [&](int64_t j) {
      if (j >= 0 && size_t(j) < n && !reach[size_t(j)]) {
        reach[size_t(j)] = true;
        work.push_back(size_t(j));
      }
    };
    const Instr& in = code[i];
    if (in.op == Op::Ret || in.op == Op::Halt) {
    } else if (in.op == Op::Jmp) {
      add(in.arg);
    } else if (in.op == Op::Jz || in.op == Op::Jnz) {
      add(in.arg);
      add(int64_t(i) + 1);
    } else {
      add(int64_t(i) + 1);
    }
  }
  bool any = false;
  for (bool r : reach) if (!r) any = true;
  if (!any) return false;
  std::vector<size_t> map(n + 1, 0);
  std::vector<Instr> out;
  out.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    map[i] = out.size();
    if (reach[i]) out.push_back(code[i]);
  }
  map[n] = out.size();
  for (Instr& in : out) {
    if (in.op == Op::Jmp || in.op == Op::Jz || in.op == Op::Jnz) {
      if (in.arg >= 0 && size_t(in.arg) <= n) in.arg = int32_t(map[size_t(in.arg)]);
    }
  }
  code.swap(out);
  return true;
}

inline void optimizeLocal(std::vector<Instr>& code) {
  for (int pass = 0; pass < 32; ++pass) {
    bool changed = false;
    changed |= optimizePeephole(code);
    changed |= optimizeUnreachable(code);
    if (!changed) break;
  }
}

// ---------------------------------------------------------------- compilation
inline bool compileSource(const std::string& source, const std::string& fileName, Program& out,
                          std::vector<Diagnostic>& errors, bool optimize = true) {
  errors.clear();
  out = Program();
  Ast ast;
  try {
    Lexer lx(source, fileName);
    Parser ps(lx.lex(), fileName);
    ast = ps.parse();
  } catch (const CompileError& e) {
    errors.push_back(e.diag);
    return false;
  }
  Checker ck(ast, fileName, errors);
  if (!ck.run()) return false;
  for (auto& fn : ast.functions) foldStmt(*fn->body, fileName, errors);
  if (!errors.empty()) return false;

  int entry = -1;
  for (size_t i = 0; i < ast.functions.size(); ++i) {
    FunctionAst& fn = *ast.functions[i];
    if (fn.name == "main") entry = int(i);
    FunctionInfo info;
    info.name = fn.name;
    info.paramCount = uint16_t(fn.params.size());
    info.localCount = uint16_t(fn.localCount);
    info.retType = fn.retType;
    Emitter em(out, fn);
    em.compile();
    info.codeStart = em.codeStart();
    info.codeCount = em.codeCount();
    out.functions.push_back(info);
  }
  if (entry < 0) {
    errors.push_back({fileName, Loc{1, 1}, "fonction main manquante"});
    return false;
  }
  out.entry = uint32_t(entry);

  if (optimize) {
    std::vector<std::vector<Instr>> per(out.functions.size());
    for (size_t fi = 0; fi < out.functions.size(); ++fi) {
      const FunctionInfo& f = out.functions[fi];
      std::vector<Instr> local(out.code.begin() + f.codeStart,
                               out.code.begin() + f.codeStart + f.codeCount);
      for (Instr& in : local) {
        if (in.op == Op::Jmp || in.op == Op::Jz || in.op == Op::Jnz)
          in.arg -= int32_t(f.codeStart);
      }
      optimizeLocal(local);
      per[fi] = std::move(local);
    }
    out.code.clear();
    for (size_t fi = 0; fi < out.functions.size(); ++fi) {
      FunctionInfo& f = out.functions[fi];
      f.codeStart = uint32_t(out.code.size());
      for (Instr in : per[fi]) {
        if (in.op == Op::Jmp || in.op == Op::Jz || in.op == Op::Jnz)
          in.arg += int32_t(f.codeStart);
        out.code.push_back(in);
      }
      f.codeCount = uint32_t(out.code.size()) - f.codeStart;
    }
  }

  out.files.clear();
  out.files.push_back(fileName);
  out.lines.clear();
  for (const FunctionInfo& f : out.functions) {
    for (uint32_t pc = f.codeStart; pc < f.codeStart + f.codeCount; ++pc) {
      out.lines.push_back({pc, 0, out.code[pc].loc.line, out.code[pc].loc.col});
    }
  }

  std::string why;
  if (!validateProgram(out, &why)) {
    errors.push_back({fileName, Loc{1, 1}, "programme GPX3 invalide : " + why});
    return false;
  }
  return true;
}

}  // namespace gpx3
