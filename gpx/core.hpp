// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// GPX3 : types de base, diagnostics, encodage binaire et instructions.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace gpx3 {

enum class Type : uint32_t { Void = 0, Int = 1, Bool = 2 };

inline const char* typeName(Type t) {
  switch (t) {
    case Type::Void: return "void";
    case Type::Int: return "int";
    case Type::Bool: return "bool";
  }
  return "?";
}

struct Loc {
  uint32_t line = 1;
  uint32_t col = 1;
};

struct Diagnostic {
  std::string file;
  Loc loc;
  std::string message;

  std::string format() const {
    char buf[48];
    std::snprintf(buf, sizeof buf, ":%u:%u: erreur: ", loc.line, loc.col);
    return file + buf + message;
  }
};

inline void put16(std::vector<uint8_t>& out, uint16_t v) {
  out.push_back(uint8_t(v));
  out.push_back(uint8_t(v >> 8));
}

inline void put32(std::vector<uint8_t>& out, uint32_t v) {
  out.push_back(uint8_t(v));
  out.push_back(uint8_t(v >> 8));
  out.push_back(uint8_t(v >> 16));
  out.push_back(uint8_t(v >> 24));
}

inline uint16_t get16(const uint8_t* p) {
  return uint16_t(p[0]) | uint16_t(uint16_t(p[1]) << 8);
}

inline uint32_t get32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) |
         (uint32_t(p[3]) << 24);
}

inline uint32_t fnv1a(const uint8_t* data, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i) h = (h ^ data[i]) * 16777619u;
  return h;
}

inline int32_t fromBits(uint32_t u) {
  int32_t v;
  std::memcpy(&v, &u, 4);
  return v;
}

// Opcodes de la machine GPX3 (pile + variables locales).
enum class Op : uint8_t {
  Nop = 0,
  PushI32 = 1,
  LoadLocal = 2,
  StoreLocal = 3,
  Pop = 4,
  Neg = 5,
  Not = 6,
  Add = 7,
  Sub = 8,
  Mul = 9,
  Div = 10,
  Mod = 11,
  Eq = 12,
  Ne = 13,
  Lt = 14,
  Le = 15,
  Gt = 16,
  Ge = 17,
  Jmp = 18,
  Jz = 19,
  Jnz = 20,
  Call = 21,
  Ret = 22,
  Builtin = 23,
  Halt = 24,
  Last = 24
};

inline bool validOp(uint32_t v) { return v <= uint32_t(Op::Last); }

inline bool isBinaryOp(Op op) {
  return op >= Op::Add && op <= Op::Ge;
}

inline const char* opName(Op op) {
  switch (op) {
    case Op::Nop: return "NOP";
    case Op::PushI32: return "PUSH";
    case Op::LoadLocal: return "LOAD";
    case Op::StoreLocal: return "STORE";
    case Op::Pop: return "POP";
    case Op::Neg: return "NEG";
    case Op::Not: return "NOT";
    case Op::Add: return "ADD";
    case Op::Sub: return "SUB";
    case Op::Mul: return "MUL";
    case Op::Div: return "DIV";
    case Op::Mod: return "MOD";
    case Op::Eq: return "EQ";
    case Op::Ne: return "NE";
    case Op::Lt: return "LT";
    case Op::Le: return "LE";
    case Op::Gt: return "GT";
    case Op::Ge: return "GE";
    case Op::Jmp: return "JMP";
    case Op::Jz: return "JZ";
    case Op::Jnz: return "JNZ";
    case Op::Call: return "CALL";
    case Op::Ret: return "RET";
    case Op::Builtin: return "BUILTIN";
    case Op::Halt: return "HALT";
  }
  return "?";
}

struct Instr {
  Op op = Op::Nop;
  int32_t arg = 0;
  Loc loc;
};

enum class Builtin : uint32_t {
  Clear = 0,
  Color = 1,
  Rect = 2,
  Frame = 3,
  Input = 4,
  Sound = 5,
  Quit = 6,
  Last = 6
};

struct BuiltinInfo {
  const char* name;
  uint8_t argc;
  Type params[4];
  Type ret;
};

inline const BuiltinInfo& builtinInfo(uint32_t id) {
  static const BuiltinInfo table[] = {
      {"clear", 3, {Type::Int, Type::Int, Type::Int, Type::Void}, Type::Void},
      {"color", 3, {Type::Int, Type::Int, Type::Int, Type::Void}, Type::Void},
      {"rect", 4, {Type::Int, Type::Int, Type::Int, Type::Int}, Type::Void},
      {"frame", 0, {Type::Void, Type::Void, Type::Void, Type::Void}, Type::Void},
      {"input", 0, {Type::Void, Type::Void, Type::Void, Type::Void}, Type::Int},
      {"sound", 3, {Type::Int, Type::Int, Type::Int, Type::Void}, Type::Void},
      {"quit", 0, {Type::Void, Type::Void, Type::Void, Type::Void}, Type::Void},
  };
  static const BuiltinInfo unknown = {"?", 0, {Type::Void, Type::Void, Type::Void, Type::Void},
                                      Type::Void};
  if (id > uint32_t(Builtin::Last)) return unknown;
  return table[id];
}

inline int builtinId(const std::string& name) {
  for (uint32_t i = 0; i <= uint32_t(Builtin::Last); ++i)
    if (name == builtinInfo(i).name) return int(i);
  return -1;
}

}  // namespace gpx3
