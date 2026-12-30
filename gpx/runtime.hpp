// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Machine virtuelle GPX3 : pile, appels, framebuffer 320x180 et primitives.
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "gpx/format.hpp"

namespace gpx3 {

struct SoundEvent {
  int hz = 440;
  int ms = 100;
  int vol = 100;
};

class Vm {
 public:
  static constexpr int GW = 320;
  static constexpr int GH = 180;
  static constexpr uint64_t kFrameBudget = 5000000;

  Program program;
  std::vector<uint32_t> fb;
  std::vector<SoundEvent> sounds;
  bool exited = false;
  bool frameDone = false;
  int exitCode = 0;
  uint64_t framesRun = 0;
  std::string error;
  std::string savePath;

  Vm() : fb(size_t(GW) * GH, 0xFF000000u) {}

  bool loadBytes(const std::vector<uint8_t>& bytes, std::string* why = nullptr) {
    Program p;
    std::string e;
    if (!parseProgram(bytes, p, &e)) {
      if (why) *why = e;
      error.clear();
      loaded_ = false;
      return false;
    }
    program = std::move(p);
    reset();
    return true;
  }

  void reset() {
    if (program.functions.empty()) return;
    fb.assign(size_t(GW) * GH, 0xFF000000u);
    sounds.clear();
    stack_.clear();
    frames_.clear();
    exited = false;
    frameDone = false;
    exitCode = 0;
    framesRun = 0;
    error.clear();
    inputMask_ = 0;
    cr_ = cg_ = cb_ = 0;
    const FunctionInfo& mainFn = program.functions[program.entry];
    pc_ = mainFn.codeStart;
    stack_.assign(mainFn.localCount, 0);
    frames_.push_back({program.entry, 0, 0});
    loaded_ = true;
  }

  bool runFrame(uint32_t mask = 0) {
    if (!loaded_ || frames_.empty()) {
      error = "aucun programme GPX3 charge";
      return false;
    }
    if (exited) return error.empty();
    inputMask_ = mask;
    frameDone = false;
    uint64_t used = 0;
    while (!frameDone && !exited && error.empty() && used < kFrameBudget) {
      step();
      ++used;
    }
    if (error.empty() && !frameDone && !exited)
      fail("budget d'instructions depasse (frame() manquant ?)");
    if (frameDone) ++framesRun;
    return error.empty();
  }

  std::vector<uint8_t> saveState() const {
    std::vector<uint8_t> out;
    if (!loaded_ || frames_.empty()) return out;
    out.insert(out.end(), {'G', '3', 'S', 'T'});
    put32(out, 1);
    put32(out, programSignature(program));
    put32(out, pc_);
    put32(out, inputMask_);
    put32(out, cr_);
    put32(out, cg_);
    put32(out, cb_);
    put32(out, exited ? 1u : 0u);
    put32(out, frameDone ? 1u : 0u);
    put32(out, uint32_t(exitCode));
    put32(out, uint32_t(framesRun & 0xFFFFFFFFu));
    put32(out, uint32_t(framesRun >> 32));
    put32(out, uint32_t(stack_.size()));
    put32(out, uint32_t(frames_.size()));
    for (int32_t v : stack_) put32(out, uint32_t(v));
    for (const Frame& f : frames_) {
      put32(out, f.func);
      put32(out, f.returnPc);
      put32(out, uint32_t(f.base));
    }
    put32(out, uint32_t(fb.size()));
    for (uint32_t px : fb) put32(out, px);
    return out;
  }

  bool loadState(const std::vector<uint8_t>& bytes, std::string* why = nullptr) {
    auto failLoad = [&](const char* msg) {
      if (why) *why = msg;
      return false;
    };
    if (!loaded_ || program.functions.empty()) return failLoad("aucun programme GPX3 charge");
    if (bytes.size() < 64 || std::memcmp(bytes.data(), "G3ST", 4) != 0)
      return failLoad("etat GPX3 invalide");
    size_t p = 4;
    auto rd32 = [&](uint32_t& v) {
      if (p + 4 > bytes.size()) return false;
      v = get32(bytes.data() + p);
      p += 4;
      return true;
    };
    uint32_t version = 0, sig = 0, pc = 0, mask = 0, r = 0, g = 0, b = 0;
    uint32_t ex = 0, fd = 0, code = 0, runLo = 0, runHi = 0, stackN = 0, frameN = 0;
    if (!rd32(version) || !rd32(sig) || !rd32(pc) || !rd32(mask) || !rd32(r) || !rd32(g) ||
        !rd32(b) || !rd32(ex) || !rd32(fd) || !rd32(code) || !rd32(runLo) || !rd32(runHi) ||
        !rd32(stackN) || !rd32(frameN))
      return failLoad("etat GPX3 tronque");
    if (version != 1) return failLoad("version d'etat GPX3 non geree");
    if (sig != programSignature(program)) return failLoad("etat GPX3 incompatible avec le programme");
    if (pc >= program.code.size()) return failLoad("compteur programme d'etat invalide");
    if (r > 255 || g > 255 || b > 255) return failLoad("couleur d'etat invalide");
    if (stackN > 65536 || frameN == 0 || frameN > 256) return failLoad("pile d'etat invalide");
    if (bytes.size() < p + size_t(stackN) * 4 + size_t(frameN) * 12 + 4)
      return failLoad("etat GPX3 tronque");
    std::vector<int32_t> stack;
    stack.reserve(stackN);
    for (uint32_t i = 0; i < stackN; ++i) {
      uint32_t w = 0;
      if (!rd32(w)) return failLoad("etat GPX3 tronque");
      stack.push_back(int32_t(w));
    }
    std::vector<Frame> frames;
    frames.reserve(frameN);
    for (uint32_t i = 0; i < frameN; ++i) {
      uint32_t fn = 0, ret = 0, base = 0;
      if (!rd32(fn) || !rd32(ret) || !rd32(base)) return failLoad("etat GPX3 tronque");
      if (fn >= program.functions.size()) return failLoad("fonction d'etat invalide");
      const FunctionInfo& fi = program.functions[fn];
      if (base > stack.size() || base + fi.localCount > stack.size())
        return failLoad("cadre d'appel d'etat invalide");
      if (i > 0 && (ret >= program.code.size() || ret < fi.codeStart ||
                    ret > fi.codeStart + fi.codeCount))
        return failLoad("retour d'appel d'etat invalide");
      frames.push_back({fn, ret, base});
    }
    uint32_t fbN = 0;
    if (!rd32(fbN) || fbN != uint32_t(GW * GH)) return failLoad("framebuffer d'etat invalide");
    if (p + size_t(fbN) * 4 != bytes.size()) return failLoad("taille d'etat GPX3 incoherente");
    std::vector<uint32_t> snapshot;
    snapshot.reserve(fbN);
    for (uint32_t i = 0; i < fbN; ++i) {
      uint32_t px = 0;
      if (!rd32(px)) return failLoad("etat GPX3 tronque");
      snapshot.push_back(px);
    }
    pc_ = pc;
    curPc_ = pc;
    inputMask_ = mask;
    cr_ = uint8_t(r);
    cg_ = uint8_t(g);
    cb_ = uint8_t(b);
    exited = ex != 0;
    frameDone = fd != 0;
    exitCode = int32_t(code);
    framesRun = (uint64_t(runHi) << 32) | runLo;
    stack_ = std::move(stack);
    frames_ = std::move(frames);
    fb = std::move(snapshot);
    sounds.clear();
    error.clear();
    return true;
  }

 private:
  struct Frame {
    uint32_t func;
    uint32_t returnPc;
    size_t base;
  };
  bool loaded_ = false;
  std::vector<int32_t> stack_;
  std::vector<Frame> frames_;
  uint32_t pc_ = 0;
  uint32_t curPc_ = 0;
  uint32_t inputMask_ = 0;
  uint8_t cr_ = 0, cg_ = 0, cb_ = 0;

  void fail(const std::string& msg) {
    if (!error.empty()) return;
    std::string where = "pc " + std::to_string(curPc_);
    if (const LineEntry* le = program.lineFor(curPc_)) {
      if (le->file < program.files.size()) {
        where = program.files[le->file] + ":" + std::to_string(le->line) + ":" +
                std::to_string(le->col);
      }
    }
    error = where + ": erreur d'execution: " + msg;
  }

  size_t stackFloor() const {
    const Frame& f = frames_.back();
    return f.base + program.functions[f.func].localCount;
  }

  bool push(int32_t v) {
    if (stack_.size() >= 65536) {
      fail("pile debordement");
      return false;
    }
    stack_.push_back(v);
    return true;
  }

  bool pop(int32_t& out) {
    if (frames_.empty() || stack_.size() <= stackFloor()) {
      fail("pile vide");
      return false;
    }
    out = stack_.back();
    stack_.pop_back();
    return true;
  }

  void drawRect(int64_t x, int64_t y, int64_t w, int64_t h) {
    int64_t x0 = std::max<int64_t>(0, x);
    int64_t y0 = std::max<int64_t>(0, y);
    int64_t x1 = std::min<int64_t>(GW, x + w);
    int64_t y1 = std::min<int64_t>(GH, y + h);
    if (x0 >= x1 || y0 >= y1) return;
    uint32_t col = 0xFF000000u | (uint32_t(cr_) << 16) | (uint32_t(cg_) << 8) | cb_;
    for (int64_t yy = y0; yy < y1; ++yy)
      for (int64_t xx = x0; xx < x1; ++xx) fb[size_t(yy * GW + xx)] = col;
  }

  void builtin(uint32_t id) {
    switch (Builtin(id)) {
      case Builtin::Clear: {
        int32_t b, g, r;
        if (!pop(b) || !pop(g) || !pop(r)) return;
        cr_ = uint8_t(std::clamp(r, 0, 255));
        cg_ = uint8_t(std::clamp(g, 0, 255));
        cb_ = uint8_t(std::clamp(b, 0, 255));
        uint32_t col = 0xFF000000u | (uint32_t(cr_) << 16) | (uint32_t(cg_) << 8) | cb_;
        std::fill(fb.begin(), fb.end(), col);
        break;
      }
      case Builtin::Color: {
        int32_t b, g, r;
        if (!pop(b) || !pop(g) || !pop(r)) return;
        cr_ = uint8_t(std::clamp(r, 0, 255));
        cg_ = uint8_t(std::clamp(g, 0, 255));
        cb_ = uint8_t(std::clamp(b, 0, 255));
        break;
      }
      case Builtin::Rect: {
        int32_t h, w, y, x;
        if (!pop(h) || !pop(w) || !pop(y) || !pop(x)) return;
        drawRect(x, y, w, h);
        break;
      }
      case Builtin::Frame:
        frameDone = true;
        break;
      case Builtin::Input:
        push(int32_t(inputMask_));
        break;
      case Builtin::Sound: {
        int32_t vol, ms, hz;
        if (!pop(vol) || !pop(ms) || !pop(hz)) return;
        if (sounds.size() < 16)
          sounds.push_back({std::clamp(hz, 40, 4000), std::clamp(ms, 10, 2000),
                            std::clamp(vol, 0, 100)});
        break;
      }
      case Builtin::Quit:
        exited = true;
        exitCode = 0;
        break;
      default:
        fail("primitive inconnue");
        break;
    }
  }

  void step() {
    if (error.empty() == false || exited || frameDone) return;
    if (pc_ >= program.code.size()) {
      curPc_ = pc_;
      fail("compteur programme hors du code");
      return;
    }
    curPc_ = pc_;
    const Instr in = program.code[pc_];
    uint32_t next = pc_ + 1;
    auto bin = [&](Op op) {
      int32_t b, a;
      if (!pop(b) || !pop(a)) return;
      int32_t v = 0;
      bool ok = true;
      switch (op) {
        case Op::Add: v = fromBits(uint32_t(a) + uint32_t(b)); break;
        case Op::Sub: v = fromBits(uint32_t(a) - uint32_t(b)); break;
        case Op::Mul: v = fromBits(uint32_t(a) * uint32_t(b)); break;
        case Op::Div:
          if (b == 0) { fail("division par zero"); ok = false; break; }
          v = fromBits(uint32_t(int64_t(a) / int64_t(b)));
          break;
        case Op::Mod:
          if (b == 0) { fail("modulo par zero"); ok = false; break; }
          v = fromBits(uint32_t(int64_t(a) % int64_t(b)));
          break;
        case Op::Eq: v = a == b ? 1 : 0; break;
        case Op::Ne: v = a != b ? 1 : 0; break;
        case Op::Lt: v = a < b ? 1 : 0; break;
        case Op::Le: v = a <= b ? 1 : 0; break;
        case Op::Gt: v = a > b ? 1 : 0; break;
        case Op::Ge: v = a >= b ? 1 : 0; break;
        default: ok = false; break;
      }
      if (ok) push(v);
    };
    switch (in.op) {
      case Op::Nop:
        break;
      case Op::PushI32:
        push(in.arg);
        break;
      case Op::LoadLocal: {
        const Frame& f = frames_.back();
        if (in.arg < 0 || uint32_t(in.arg) >= program.functions[f.func].localCount) {
          fail("variable locale invalide");
          break;
        }
        push(stack_[f.base + size_t(in.arg)]);
        break;
      }
      case Op::StoreLocal: {
        int32_t v;
        if (!pop(v)) break;
        const Frame& f = frames_.back();
        if (in.arg < 0 || uint32_t(in.arg) >= program.functions[f.func].localCount) {
          fail("variable locale invalide");
          break;
        }
        stack_[f.base + size_t(in.arg)] = v;
        break;
      }
      case Op::Pop: {
        int32_t tmp;
        pop(tmp);
        break;
      }
      case Op::Neg: {
        int32_t v;
        if (!pop(v)) break;
        push(fromBits(uint32_t(0) - uint32_t(v)));
        break;
      }
      case Op::Not: {
        int32_t v;
        if (!pop(v)) break;
        push(v == 0 ? 1 : 0);
        break;
      }
      case Op::Add:
      case Op::Sub:
      case Op::Mul:
      case Op::Div:
      case Op::Mod:
      case Op::Eq:
      case Op::Ne:
      case Op::Lt:
      case Op::Le:
      case Op::Gt:
      case Op::Ge:
        bin(in.op);
        break;
      case Op::Jmp:
        if (in.arg < 0) { fail("saut invalide"); break; }
        next = uint32_t(in.arg);
        break;
      case Op::Jz:
      case Op::Jnz: {
        int32_t cond;
        if (!pop(cond)) break;
        bool take = in.op == Op::Jz ? cond == 0 : cond != 0;
        if (take) {
          if (in.arg < 0) { fail("saut invalide"); break; }
          next = uint32_t(in.arg);
        }
        break;
      }
      case Op::Call: {
        if (in.arg < 0 || uint32_t(in.arg) >= program.functions.size()) {
          fail("appel de fonction invalide");
          break;
        }
        if (frames_.size() >= 256) {
          fail("pile d'appels trop profonde");
          break;
        }
        const FunctionInfo& callee = program.functions[size_t(in.arg)];
        size_t argc = callee.paramCount;
        const Frame& cur = frames_.back();
        size_t floor = cur.base + program.functions[cur.func].localCount;
        if (stack_.size() < floor + argc) {
          fail("arguments insuffisants pour l'appel");
          break;
        }
        if (argc > callee.localCount) {
          fail("parametres incoherents");
          break;
        }
        size_t base = stack_.size() - argc;
        size_t needed = base + callee.localCount;
        if (needed > 65536) {
          fail("pile debordement");
          break;
        }
        stack_.resize(needed, 0);
        frames_.push_back({uint32_t(in.arg), pc_ + 1, base});
        next = callee.codeStart;
        break;
      }
      case Op::Ret: {
        if (frames_.empty()) {
          fail("retour sans appel");
          break;
        }
        Frame fr = frames_.back();
        const FunctionInfo& fn = program.functions[fr.func];
        int32_t rv = 0;
        if (fn.retType != Type::Void) {
          if (!pop(rv)) break;
        }
        frames_.pop_back();
        stack_.resize(fr.base);
        if (frames_.empty()) {
          exited = true;
          exitCode = fn.retType == Type::Void ? 0 : rv;
          break;
        }
        if (fn.retType != Type::Void && !push(rv)) break;
        next = fr.returnPc;
        break;
      }
      case Op::Builtin:
        if (in.arg < 0 || uint32_t(in.arg) > uint32_t(Builtin::Last)) {
          fail("primitive inconnue");
          break;
        }
        builtin(uint32_t(in.arg));
        break;
      case Op::Halt:
        exited = true;
        break;
      default:
        fail("instruction GPX3 inconnue");
        break;
    }
    if (error.empty() && !exited) pc_ = next;
  }
};

}  // namespace gpx3
