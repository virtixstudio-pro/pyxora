// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Conteneur GPX3 versionne : sections fonctions, code et debogage.
#pragma once

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "gpx/core.hpp"

namespace gpx3 {

// Version 2 : sections optionnelles metadonnees et ressources embarquees.
constexpr uint32_t kFormatVersion = 2;
constexpr uint32_t kHeaderSize = 64;
constexpr uint32_t kSectionFunctions = 1;
constexpr uint32_t kSectionCode = 2;
constexpr uint32_t kSectionDebug = 3;
constexpr uint32_t kSectionMetadata = 4;
constexpr uint32_t kSectionAssets = 5;
constexpr size_t kMaxFileSize = 64u * 1024u * 1024u;
constexpr uint32_t kMaxFunctions = 4096;
constexpr uint32_t kMaxInstructions = 1u << 20;
constexpr uint32_t kMaxMetadata = 128;
constexpr uint32_t kMaxAssets = 1024;

enum class AssetKind : uint32_t { Blob = 0, Png = 1 };

struct MetaEntry {
  std::string key;
  std::string value;
};

struct Asset {
  std::string name;
  AssetKind kind = AssetKind::Blob;
  uint16_t width = 0;
  uint16_t height = 0;
  std::vector<uint8_t> data;
};

struct FunctionInfo {
  std::string name;
  uint32_t codeStart = 0;
  uint32_t codeCount = 0;
  uint16_t paramCount = 0;
  uint16_t localCount = 0;
  Type retType = Type::Void;
};

struct LineEntry {
  uint32_t pc = 0;
  uint32_t file = 0;
  uint32_t line = 1;
  uint32_t col = 1;
};

struct Program {
  uint32_t entry = 0;
  std::vector<FunctionInfo> functions;
  std::vector<Instr> code;
  std::vector<std::string> files;
  std::vector<LineEntry> lines;
  std::vector<MetaEntry> metadata;
  std::vector<Asset> assets;

  const LineEntry* lineFor(uint32_t pc) const {
    auto it = std::upper_bound(lines.begin(), lines.end(), pc,
                               [](uint32_t v, const LineEntry& e) { return v < e.pc; });
    if (it == lines.begin()) return nullptr;
    --it;
    return &*it;
  }
  std::string meta(const std::string& key) const {
    for (const MetaEntry& e : metadata)
      if (e.key == key) return e.value;
    return {};
  }
  const Asset* findAsset(const std::string& name) const {
    for (const Asset& a : assets)
      if (a.name == name) return &a;
    return nullptr;
  }
};

inline uint32_t programSignature(const Program& p) {
  uint32_t h = 2166136261u;
  auto add = [&](const void* data, size_t n) {
    const uint8_t* b = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 16777619u;
  };
  auto add32 = [&](uint32_t v) {
    uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
    add(b, 4);
  };
  add32(p.entry);
  add32(uint32_t(p.functions.size()));
  for (const FunctionInfo& f : p.functions) {
    add32(uint32_t(f.name.size()));
    add(f.name.data(), f.name.size());
    add32(f.codeStart);
    add32(f.codeCount);
    add32(uint32_t(f.paramCount) | (uint32_t(f.localCount) << 16));
    add32(uint32_t(f.retType));
  }
  add32(uint32_t(p.code.size()));
  for (const Instr& in : p.code) {
    add32(uint32_t(in.op));
    add32(uint32_t(in.arg));
  }
  add32(uint32_t(p.metadata.size()));
  for (const MetaEntry& e : p.metadata) {
    add32(uint32_t(e.key.size()));
    add(e.key.data(), e.key.size());
    add32(uint32_t(e.value.size()));
    add(e.value.data(), e.value.size());
  }
  add32(uint32_t(p.assets.size()));
  for (const Asset& a : p.assets) {
    add32(uint32_t(a.name.size()));
    add(a.name.data(), a.name.size());
    add32(uint32_t(a.kind));
    add32(uint32_t(a.width) | (uint32_t(a.height) << 16));
    add32(uint32_t(a.data.size()));
    add(a.data.data(), a.data.size());
  }
  return h;
}

inline bool validateProgram(const Program& p, std::string* err) {
  auto fail = [&](const std::string& m) {
    if (err) *err = m;
    return false;
  };
  if (p.functions.empty()) return fail("aucune fonction");
  if (p.functions.size() > kMaxFunctions) return fail("trop de fonctions");
  if (p.code.empty()) return fail("code vide");
  if (p.code.size() > kMaxInstructions) return fail("code trop volumineux");
  if (p.entry >= p.functions.size()) return fail("fonction d'entree invalide");
  const FunctionInfo& mainFn = p.functions[p.entry];
  if (mainFn.name != "main") return fail("la fonction d'entree doit s'appeler main");
  if (mainFn.paramCount != 0) return fail("main ne doit pas avoir de parametre");
  if (mainFn.retType != Type::Int) return fail("main doit retourner int");

  std::vector<size_t> order(p.functions.size());
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::sort(order.begin(), order.end(),
            [&](size_t a, size_t b) { return p.functions[a].codeStart < p.functions[b].codeStart; });
  uint32_t expect = 0;
  for (size_t idx : order) {
    const FunctionInfo& f = p.functions[idx];
    if (f.name.empty() || f.name.size() > 255) return fail("nom de fonction invalide");
    if (f.paramCount > 64) return fail("trop de parametres dans " + f.name);
    if (f.localCount > 1024) return fail("trop de variables locales dans " + f.name);
    if (f.paramCount > f.localCount) return fail("nombre de parametres incoherent dans " + f.name);
    if (f.retType != Type::Void && f.retType != Type::Int && f.retType != Type::Bool)
      return fail("type de retour invalide dans " + f.name);
    if (f.codeCount == 0) return fail("fonction vide : " + f.name);
    if (f.codeStart != expect) return fail("plages de code non contigues");
    if (f.codeStart > p.code.size() || f.codeCount > p.code.size() - f.codeStart)
      return fail("plage de code hors limites dans " + f.name);
    expect = f.codeStart + f.codeCount;
  }
  if (expect != p.code.size()) return fail("code non couvert par les fonctions");

  for (size_t fi = 0; fi < p.functions.size(); ++fi) {
    const FunctionInfo& f = p.functions[fi];
    uint32_t start = f.codeStart, end = f.codeStart + f.codeCount;
    for (uint32_t pc = start; pc < end; ++pc) {
      const Instr& in = p.code[pc];
      uint32_t op = uint32_t(in.op);
      if (!validOp(op)) return fail("opcode inconnu a l'instruction " + std::to_string(pc));
      switch (in.op) {
        case Op::LoadLocal:
        case Op::StoreLocal:
          if (in.arg < 0 || uint32_t(in.arg) >= f.localCount)
            return fail("variable locale hors limites a l'instruction " + std::to_string(pc));
          break;
        case Op::Jmp:
        case Op::Jz:
        case Op::Jnz:
          if (in.arg < 0 || uint32_t(in.arg) < start || uint32_t(in.arg) >= end)
            return fail("saut hors de la fonction a l'instruction " + std::to_string(pc));
          break;
        case Op::Call:
          if (in.arg < 0 || uint32_t(in.arg) >= p.functions.size())
            return fail("appel de fonction invalide a l'instruction " + std::to_string(pc));
          break;
        case Op::Builtin:
          if (in.arg < 0 || uint32_t(in.arg) > uint32_t(Builtin::Last))
            return fail("primitive inconnue a l'instruction " + std::to_string(pc));
          break;
        default:
          break;
      }
    }
  }

  if (!p.files.empty()) {
    for (size_t i = 0; i < p.files.size(); ++i)
      if (p.files[i].empty() || p.files[i].size() > 4096)
        return fail("nom de fichier de debogage invalide");
  }
  uint32_t lastPc = 0;
  for (size_t i = 0; i < p.lines.size(); ++i) {
    const LineEntry& e = p.lines[i];
    if (i > 0 && e.pc < lastPc) return fail("table de lignes non triee");
    lastPc = e.pc;
    if (e.pc >= p.code.size()) return fail("ligne de debogage hors du code");
    if (p.files.empty() || e.file >= p.files.size()) return fail("fichier de debogage invalide");
    if (e.line == 0 || e.col == 0) return fail("position de debogage invalide");
  }

  if (p.metadata.size() > kMaxMetadata) return fail("trop de metadonnees");
  for (size_t i = 0; i < p.metadata.size(); ++i) {
    const MetaEntry& e = p.metadata[i];
    if (e.key.empty() || e.key.size() > 64) return fail("cle de metadonnee invalide");
    if (e.value.size() > 4096) return fail("valeur de metadonnee trop longue : " + e.key);
    for (size_t j = 0; j < i; ++j)
      if (p.metadata[j].key == e.key) return fail("cle de metadonnee en double : " + e.key);
  }
  if (p.assets.size() > kMaxAssets) return fail("trop de ressources");
  size_t totalAssetBytes = 0;
  for (size_t i = 0; i < p.assets.size(); ++i) {
    const Asset& a = p.assets[i];
    if (a.name.empty() || a.name.size() > 255) return fail("nom de ressource invalide");
    if (a.kind != AssetKind::Blob && a.kind != AssetKind::Png)
      return fail("type de ressource inconnu : " + a.name);
    if (a.kind == AssetKind::Png && (a.width == 0 || a.height == 0))
      return fail("dimensions PNG invalides : " + a.name);
    if (a.data.empty()) return fail("ressource vide : " + a.name);
    if (a.data.size() > kMaxFileSize || totalAssetBytes > kMaxFileSize - a.data.size())
      return fail("ressources trop volumineuses");
    totalAssetBytes += a.data.size();
    for (size_t j = 0; j < i; ++j)
      if (p.assets[j].name == a.name) return fail("ressource en double : " + a.name);
  }
  for (const char* ref : {"cover", "logo"}) {
    std::string name = p.meta(ref);
    if (!name.empty() && !p.findAsset(name))
      return fail(std::string("ressource ") + ref + " introuvable : " + name);
  }
  return true;
}

inline bool serializeProgram(const Program& p, std::vector<uint8_t>& out, std::string* err,
                             uint32_t version = kFormatVersion) {
  if (version < 1 || version > kFormatVersion) {
    if (err) *err = "version GPX3 demandee non geree";
    return false;
  }
  if (!validateProgram(p, err)) return false;
  if (version < 2 && (!p.metadata.empty() || !p.assets.empty())) {
    if (err) *err = "metadonnees et ressources exigent GPX3 v2";
    return false;
  }
  out.clear();

  std::vector<uint8_t> functions;
  put32(functions, uint32_t(p.functions.size()));
  for (const FunctionInfo& f : p.functions) {
    put32(functions, uint32_t(f.name.size()));
    functions.insert(functions.end(), f.name.begin(), f.name.end());
    put32(functions, f.codeStart);
    put32(functions, f.codeCount);
    put16(functions, f.paramCount);
    put16(functions, f.localCount);
    put32(functions, uint32_t(f.retType));
  }

  std::vector<uint8_t> code;
  code.reserve(p.code.size() * 8);
  for (const Instr& in : p.code) {
    code.push_back(uint8_t(in.op));
    code.push_back(0);
    code.push_back(0);
    code.push_back(0);
    put32(code, uint32_t(in.arg));
  }

  std::vector<uint8_t> debug;
  put32(debug, uint32_t(p.files.size()));
  for (const std::string& s : p.files) {
    put32(debug, uint32_t(s.size()));
    debug.insert(debug.end(), s.begin(), s.end());
  }
  put32(debug, uint32_t(p.lines.size()));
  for (const LineEntry& e : p.lines) {
    put32(debug, e.pc);
    put32(debug, e.file);
    put32(debug, e.line);
    put32(debug, e.col);
  }

  std::vector<uint8_t> metadata;
  std::vector<uint8_t> assets;
  if (version >= 2) {
    put32(metadata, uint32_t(p.metadata.size()));
    for (const MetaEntry& e : p.metadata) {
      put32(metadata, uint32_t(e.key.size()));
      metadata.insert(metadata.end(), e.key.begin(), e.key.end());
      put32(metadata, uint32_t(e.value.size()));
      metadata.insert(metadata.end(), e.value.begin(), e.value.end());
    }
    put32(assets, uint32_t(p.assets.size()));
    for (const Asset& a : p.assets) {
      put32(assets, uint32_t(a.name.size()));
      assets.insert(assets.end(), a.name.begin(), a.name.end());
      put32(assets, uint32_t(a.kind));
      put16(assets, a.width);
      put16(assets, a.height);
      put32(assets, uint32_t(a.data.size()));
      assets.insert(assets.end(), a.data.begin(), a.data.end());
    }
  }

  struct Section {
    uint32_t kind;
    const std::vector<uint8_t>* data;
  };
  std::vector<Section> sections = {{kSectionFunctions, &functions},
                                   {kSectionCode, &code},
                                   {kSectionDebug, &debug}};
  if (version >= 2) {
    sections.push_back({kSectionMetadata, &metadata});
    sections.push_back({kSectionAssets, &assets});
  }
  const uint32_t sectionCount = uint32_t(sections.size());
  const uint32_t tableEnd = kHeaderSize + sectionCount * 12;
  uint32_t cursor = tableEnd;
  std::vector<uint32_t> offsets(sectionCount);
  for (uint32_t i = 0; i < sectionCount; ++i) {
    cursor = (cursor + 3u) & ~3u;
    offsets[i] = cursor;
    cursor += uint32_t(sections[i].data->size());
  }
  out.assign(cursor, 0);
  std::memcpy(out.data(), "GPX3", 4);
  out[4] = uint8_t(version);
  out[5] = uint8_t(version >> 8);
  out[6] = 0;
  out[7] = 0;
  auto w32 = [&](uint32_t at, uint32_t v) {
    out[at] = uint8_t(v);
    out[at + 1] = uint8_t(v >> 8);
    out[at + 2] = uint8_t(v >> 16);
    out[at + 3] = uint8_t(v >> 24);
  };
  w32(8, kHeaderSize);
  w32(16, uint32_t(out.size()));
  w32(20, p.entry);
  w32(24, sectionCount);
  uint32_t toff = kHeaderSize;
  for (uint32_t i = 0; i < sectionCount; ++i) {
    w32(toff, sections[i].kind);
    w32(toff + 4, offsets[i]);
    w32(toff + 8, uint32_t(sections[i].data->size()));
    if (!sections[i].data->empty())
      std::memcpy(out.data() + offsets[i], sections[i].data->data(), sections[i].data->size());
    toff += 12;
  }
  w32(12, fnv1a(out.data() + kHeaderSize, out.size() - kHeaderSize));
  return true;
}

inline bool parseProgram(const std::vector<uint8_t>& bytes, Program& out, std::string* err) {
  auto fail = [&](const std::string& m) {
    if (err) *err = m;
    return false;
  };
  out = Program();
  if (bytes.size() < kHeaderSize) return fail("fichier GPX3 tronque");
  if (bytes.size() > kMaxFileSize) return fail("fichier GPX3 trop volumineux");
  if (std::memcmp(bytes.data(), "GPX3", 4) != 0) return fail("signature GPX3 absente");
  uint32_t version = get16(bytes.data() + 4);
  if (version < 1 || version > kFormatVersion) return fail("version GPX3 non geree");
  if (get16(bytes.data() + 6) != 0) return fail("drapeaux GPX3 non geres");
  if (get32(bytes.data() + 8) != kHeaderSize) return fail("en-tete GPX3 invalide");
  if (get32(bytes.data() + 16) != bytes.size()) return fail("taille GPX3 incoherente");
  for (uint32_t i = 28; i < kHeaderSize; ++i)
    if (bytes[i] != 0) return fail("reserve GPX3 non nul");
  uint32_t checksum = get32(bytes.data() + 12);
  if (checksum != fnv1a(bytes.data() + kHeaderSize, bytes.size() - kHeaderSize))
    return fail("somme de controle GPX3 invalide");
  out.entry = get32(bytes.data() + 20);
  uint32_t sectionCount = get32(bytes.data() + 24);
  if (sectionCount < 2 || sectionCount > 16) return fail("nombre de sections GPX3 invalide");
  uint64_t tableEnd64 = uint64_t(kHeaderSize) + uint64_t(sectionCount) * 12;
  if (tableEnd64 > bytes.size()) return fail("table des sections GPX3 tronquee");

  struct Span {
    uint32_t kind, offset, size;
  };
  std::vector<Span> spans;
  bool hasFunctions = false, hasCode = false, hasDebug = false;
  bool hasMetadata = false, hasAssets = false;
  for (uint32_t i = 0; i < sectionCount; ++i) {
    uint32_t at = kHeaderSize + i * 12;
    Span s{get32(bytes.data() + at), get32(bytes.data() + at + 4), get32(bytes.data() + at + 8)};
    if (s.offset < tableEnd64 || (s.offset & 3u) != 0) return fail("section GPX3 mal alignee");
    if (s.offset > bytes.size() || s.size > bytes.size() - s.offset)
      return fail("section GPX3 hors limites");
    if (s.kind == kSectionFunctions) {
      if (hasFunctions) return fail("section fonctions en double");
      hasFunctions = true;
    } else if (s.kind == kSectionCode) {
      if (hasCode) return fail("section code en double");
      hasCode = true;
    } else if (s.kind == kSectionDebug) {
      if (hasDebug) return fail("section debogage en double");
      hasDebug = true;
    } else if (s.kind == kSectionMetadata && version >= 2) {
      if (hasMetadata) return fail("section metadonnees en double");
      hasMetadata = true;
    } else if (s.kind == kSectionAssets && version >= 2) {
      if (hasAssets) return fail("section ressources en double");
      hasAssets = true;
    } else {
      return fail("section GPX3 inconnue");
    }
    spans.push_back(s);
  }
  std::sort(spans.begin(), spans.end(),
            [](const Span& a, const Span& b) { return a.offset < b.offset; });
  for (size_t i = 1; i < spans.size(); ++i)
    if (spans[i].offset < spans[i - 1].offset + spans[i - 1].size)
      return fail("sections GPX3 qui se chevauchent");
  if (!hasFunctions || !hasCode) return fail("sections obligatoires GPX3 manquantes");

  const Span* fs = nullptr;
  const Span* cs = nullptr;
  const Span* ds = nullptr;
  const Span* ms = nullptr;
  const Span* as = nullptr;
  for (const Span& s : spans) {
    if (s.kind == kSectionFunctions) fs = &s;
    else if (s.kind == kSectionCode) cs = &s;
    else if (s.kind == kSectionDebug) ds = &s;
    else if (s.kind == kSectionMetadata) ms = &s;
    else if (s.kind == kSectionAssets) as = &s;
  }

  {
    const uint8_t* d = bytes.data() + fs->offset;
    size_t n = fs->size, p = 0;
    if (n < 4) return fail("section fonctions tronquee");
    uint32_t count = get32(d);
    p = 4;
    if (count == 0 || count > kMaxFunctions) return fail("nombre de fonctions invalide");
    out.functions.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
      if (p + 4 > n) return fail("fonction GPX3 tronquee");
      uint32_t nameLen = get32(d + p);
      p += 4;
      if (nameLen == 0 || nameLen > 255 || p + nameLen + 16 > n)
        return fail("nom ou en-tete de fonction GPX3 invalide");
      FunctionInfo f;
      f.name.assign(reinterpret_cast<const char*>(d + p), nameLen);
      p += nameLen;
      f.codeStart = get32(d + p);
      f.codeCount = get32(d + p + 4);
      f.paramCount = get16(d + p + 8);
      f.localCount = get16(d + p + 10);
      uint32_t ret = get32(d + p + 12);
      if (ret > uint32_t(Type::Bool)) return fail("type de retour GPX3 invalide");
      f.retType = Type(ret);
      p += 16;
      out.functions.push_back(f);
    }
    if (p != n) return fail("donnees en trop dans la section fonctions");
  }

  {
    if (cs->size % 8 != 0) return fail("section code GPX3 mal formee");
    size_t count = cs->size / 8;
    if (count == 0 || count > kMaxInstructions) return fail("taille de code GPX3 invalide");
    out.code.reserve(count);
    const uint8_t* d = bytes.data() + cs->offset;
    for (size_t i = 0; i < count; ++i) {
      const uint8_t* q = d + i * 8;
      if (q[1] != 0 || q[2] != 0 || q[3] != 0)
        return fail("instruction GPX3 invalide a l'index " + std::to_string(i));
      uint32_t op = q[0];
      if (!validOp(op)) return fail("opcode GPX3 inconnu a l'instruction " + std::to_string(i));
      Instr in;
      in.op = Op(op);
      in.arg = int32_t(get32(q + 4));
      out.code.push_back(in);
    }
  }

  if (ds) {
    const uint8_t* d = bytes.data() + ds->offset;
    size_t n = ds->size, p = 0;
    if (n < 4) return fail("section debogage tronquee");
    uint32_t fileCount = get32(d);
    p = 4;
    if (fileCount > 4096) return fail("trop de fichiers de debogage");
    out.files.reserve(fileCount);
    for (uint32_t i = 0; i < fileCount; ++i) {
      if (p + 4 > n) return fail("fichier de debogage tronque");
      uint32_t len = get32(d + p);
      p += 4;
      if (len == 0 || len > 4096 || p + len > n) return fail("nom de fichier de debogage invalide");
      out.files.emplace_back(reinterpret_cast<const char*>(d + p), len);
      p += len;
    }
    if (p + 4 > n) return fail("table de lignes GPX3 tronquee");
    uint32_t lineCount = get32(d + p);
    p += 4;
    if (uint64_t(p) + uint64_t(lineCount) * 16 != n) return fail("table de lignes GPX3 incoherente");
    out.lines.reserve(lineCount);
    for (uint32_t i = 0; i < lineCount; ++i) {
      LineEntry e;
      e.pc = get32(d + p);
      e.file = get32(d + p + 4);
      e.line = get32(d + p + 8);
      e.col = get32(d + p + 12);
      p += 16;
      out.lines.push_back(e);
    }
  }

  if (ms) {
    const uint8_t* d = bytes.data() + ms->offset;
    size_t n = ms->size, p = 0;
    if (n < 4) return fail("section metadonnees tronquee");
    uint32_t count = get32(d);
    p = 4;
    if (count > kMaxMetadata) return fail("trop de metadonnees");
    out.metadata.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
      if (p + 4 > n) return fail("metadonnee GPX3 tronquee");
      uint32_t kl = get32(d + p);
      p += 4;
      if (kl == 0 || kl > 64 || p + kl + 4 > n) return fail("cle de metadonnee invalide");
      std::string key(reinterpret_cast<const char*>(d + p), kl);
      p += kl;
      uint32_t vl = get32(d + p);
      p += 4;
      if (vl > 4096 || p + vl > n) return fail("valeur de metadonnee invalide");
      std::string val(reinterpret_cast<const char*>(d + p), vl);
      p += vl;
      out.metadata.push_back({std::move(key), std::move(val)});
    }
    if (p != n) return fail("donnees en trop dans les metadonnees");
  }

  if (as) {
    const uint8_t* d = bytes.data() + as->offset;
    size_t n = as->size, p = 0;
    if (n < 4) return fail("section ressources tronquee");
    uint32_t count = get32(d);
    p = 4;
    if (count > kMaxAssets) return fail("trop de ressources");
    out.assets.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
      if (p + 4 > n) return fail("ressource GPX3 tronquee");
      uint32_t nl = get32(d + p);
      p += 4;
      if (nl == 0 || nl > 255 || p + nl + 12 > n) return fail("nom de ressource invalide");
      Asset a;
      a.name.assign(reinterpret_cast<const char*>(d + p), nl);
      p += nl;
      uint32_t kind = get32(d + p);
      p += 4;
      if (kind > uint32_t(AssetKind::Png)) return fail("type de ressource inconnu");
      a.kind = AssetKind(kind);
      a.width = get16(d + p);
      a.height = get16(d + p + 2);
      p += 4;
      uint32_t dl = get32(d + p);
      p += 4;
      if (dl == 0 || p + dl > n) return fail("donnees de ressource invalides : " + a.name);
      a.data.assign(d + p, d + p + dl);
      p += dl;
      out.assets.push_back(std::move(a));
    }
    if (p != n) return fail("donnees en trop dans les ressources");
  }

  return validateProgram(out, err);
}

}  // namespace gpx3
