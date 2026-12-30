// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// gpxc : compile un source GPXScript en executable GPX3 et valide les binaires.
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "gpx/compiler.hpp"

namespace {

bool readFile(const std::string& path, std::vector<uint8_t>& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  f.seekg(0, std::ios::end);
  std::streamoff n = f.tellg();
  if (n < 0 || n > 16 * 1024 * 1024) return false;
  f.seekg(0, std::ios::beg);
  out.resize(size_t(n));
  if (n > 0 && !f.read(reinterpret_cast<char*>(out.data()), n)) return false;
  return true;
}

bool readText(const std::string& path, std::string& out) {
  std::vector<uint8_t> b;
  if (!readFile(path, b)) return false;
  out.assign(b.begin(), b.end());
  return true;
}

void usage(const char* argv0) {
  std::fprintf(stderr,
               "Usage:\n"
               "  %s <source.gpx> -o <sortie.gpx3> [--no-opt] [options]\n"
               "  %s --check <fichier.gpx3>\n"
               "Options de paquetage :\n"
               "  --title <texte> --author <texte> --version <texte>\n"
               "  --description <texte> --category <texte>\n"
               "  --cover <image.png> --logo <image.png>\n"
               "  --asset <nom>=<fichier>\n",
               argv0, argv0);
}

void summary(const gpx3::Program& p, size_t bytes, uint32_t version) {
  std::printf("GPX3 v%u : %zu fonction(s), %zu instruction(s), %zu metadonnee(s), "
              "%zu ressource(s), %zu octet(s)\n",
              unsigned(version), p.functions.size(), p.code.size(), p.metadata.size(),
              p.assets.size(), bytes);
}

bool pngSize(const std::vector<uint8_t>& data, uint16_t& w, uint16_t& h) {
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (data.size() < 24 || std::memcmp(data.data(), sig, 8) != 0) return false;
  if (data[12] != 'I' || data[13] != 'H' || data[14] != 'D' || data[15] != 'R') return false;
  uint32_t pw = (uint32_t(data[16]) << 24) | (uint32_t(data[17]) << 16) |
                (uint32_t(data[18]) << 8) | data[19];
  uint32_t ph = (uint32_t(data[20]) << 24) | (uint32_t(data[21]) << 16) |
                (uint32_t(data[22]) << 8) | data[23];
  if (pw == 0 || ph == 0 || pw > 65535 || ph > 65535) return false;
  w = uint16_t(pw);
  h = uint16_t(ph);
  return true;
}

bool validAssetName(const std::string& name) {
  if (name.empty() || name.size() > 127) return false;
  for (char c : name) {
    unsigned char u = static_cast<unsigned char>(c);
    if (!(std::isalnum(u) || c == '_' || c == '-' || c == '.')) return false;
  }
  return true;
}

void setMeta(gpx3::Program& p, const std::string& key, const std::string& value) {
  for (gpx3::MetaEntry& e : p.metadata) {
    if (e.key == key) {
      e.value = value;
      return;
    }
  }
  p.metadata.push_back({key, value});
}

bool addAsset(gpx3::Program& p, const std::string& name, const std::string& path,
              bool requirePng, std::string& err) {
  if (!validAssetName(name)) {
    err = "nom de ressource invalide : " + name;
    return false;
  }
  for (const gpx3::Asset& a : p.assets) {
    if (a.name == name) {
      err = "ressource en double : " + name;
      return false;
    }
  }
  std::vector<uint8_t> data;
  if (!readFile(path, data) || data.empty()) {
    err = "lecture impossible : " + path;
    return false;
  }
  gpx3::Asset a;
  a.name = name;
  uint16_t w = 0, h = 0;
  if (pngSize(data, w, h)) {
    a.kind = gpx3::AssetKind::Png;
    a.width = w;
    a.height = h;
  } else if (requirePng) {
    err = "image PNG attendue : " + path;
    return false;
  }
  a.data = std::move(data);
  p.assets.push_back(std::move(a));
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    usage(argv[0]);
    return 2;
  }
  if (std::strcmp(argv[1], "--check") == 0) {
    if (argc != 3) {
      usage(argv[0]);
      return 2;
    }
    std::vector<uint8_t> bytes;
    if (!readFile(argv[2], bytes)) {
      std::fprintf(stderr, "%s: lecture impossible\n", argv[2]);
      return 1;
    }
    gpx3::Program p;
    std::string why;
    if (!gpx3::parseProgram(bytes, p, &why)) {
      std::fprintf(stderr, "%s: GPX3 invalide : %s\n", argv[2], why.c_str());
      return 1;
    }
    summary(p, bytes.size(), gpx3::get16(bytes.data() + 4));
    return 0;
  }

  std::string srcPath, outPath;
  bool optimize = true;
  gpx3::Program pack;
  std::string packErr;
  auto takeValue = [&](int& i, const char* opt, std::string& out) -> bool {
    if (i + 1 >= argc) {
      std::fprintf(stderr, "%s : valeur attendue\n", opt);
      return false;
    }
    out = argv[++i];
    return true;
  };
  for (int i = 1; i < argc; ++i) {
    std::string opt = argv[i];
    std::string val;
    if (opt == "-o") {
      if (!takeValue(i, "-o", outPath)) return 2;
    } else if (opt == "--no-opt") {
      optimize = false;
    } else if (opt == "--title" || opt == "--author" || opt == "--version" ||
               opt == "--description" || opt == "--category") {
      if (!takeValue(i, opt.c_str(), val)) return 2;
      setMeta(pack, opt.substr(2), val);
    } else if (opt == "--cover" || opt == "--logo") {
      if (!takeValue(i, opt.c_str(), val)) return 2;
      std::string name = opt.substr(2);
      if (!addAsset(pack, name, val, true, packErr)) {
        std::fprintf(stderr, "%s\n", packErr.c_str());
        return 1;
      }
      setMeta(pack, name, name);
    } else if (opt == "--asset") {
      if (!takeValue(i, "--asset", val)) return 2;
      size_t eq = val.find('=');
      if (eq == std::string::npos || eq == 0 || eq + 1 >= val.size()) {
        std::fprintf(stderr, "--asset : format nom=fichier attendu\n");
        return 2;
      }
      if (!addAsset(pack, val.substr(0, eq), val.substr(eq + 1), false, packErr)) {
        std::fprintf(stderr, "%s\n", packErr.c_str());
        return 1;
      }
    } else if (opt == "--help" || opt == "-h") {
      usage(argv[0]);
      return 0;
    } else if (!opt.empty() && opt[0] == '-') {
      std::fprintf(stderr, "option inconnue : %s\n", opt.c_str());
      return 2;
    } else if (srcPath.empty()) {
      srcPath = opt;
    } else {
      std::fprintf(stderr, "source en trop : %s\n", opt.c_str());
      return 2;
    }
  }
  if (srcPath.empty() || outPath.empty()) {
    usage(argv[0]);
    return 2;
  }
  std::string source;
  if (!readText(srcPath, source)) {
    std::fprintf(stderr, "%s: lecture impossible\n", srcPath.c_str());
    return 1;
  }
  gpx3::Program program;
  std::vector<gpx3::Diagnostic> diags;
  if (!gpx3::compileSource(source, srcPath, program, diags, optimize)) {
    for (const auto& d : diags) std::fprintf(stderr, "%s\n", d.format().c_str());
    return 1;
  }
  program.metadata = std::move(pack.metadata);
  program.assets = std::move(pack.assets);
  std::vector<uint8_t> bytes;
  std::string why;
  if (!gpx3::serializeProgram(program, bytes, &why)) {
    std::fprintf(stderr, "%s: serialisation impossible : %s\n", srcPath.c_str(), why.c_str());
    return 1;
  }
  gpx3::Program check;
  if (!gpx3::parseProgram(bytes, check, &why)) {
    std::fprintf(stderr, "%s: sortie invalide : %s\n", srcPath.c_str(), why.c_str());
    return 1;
  }
  std::string tmp = outPath + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f || !f.write(reinterpret_cast<const char*>(bytes.data()),
                       std::streamsize(bytes.size()))) {
      std::fprintf(stderr, "%s: ecriture impossible\n", outPath.c_str());
      std::remove(tmp.c_str());
      return 1;
    }
  }
  if (std::rename(tmp.c_str(), outPath.c_str()) != 0) {
    std::fprintf(stderr, "%s: renommage impossible\n", outPath.c_str());
    std::remove(tmp.c_str());
    return 1;
  }
  summary(program, bytes.size(), gpx3::kFormatVersion);
  return 0;
}
