// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// gpxc : compile un source GPXScript en executable GPX3 et valide les binaires.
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
               "  %s <source.gpx> -o <sortie.gpx3> [--no-opt]\n"
               "  %s --check <fichier.gpx3>\n",
               argv0, argv0);
}

void summary(const gpx3::Program& p, size_t bytes) {
  std::printf("GPX3 v%u : %zu fonction(s), %zu instruction(s), %zu octet(s)\n",
              unsigned(gpx3::kFormatVersion), p.functions.size(), p.code.size(), bytes);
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
    summary(p, bytes.size());
    return 0;
  }

  std::string srcPath, outPath;
  bool optimize = true;
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
      outPath = argv[++i];
    } else if (std::strcmp(argv[i], "--no-opt") == 0) {
      optimize = false;
    } else if (argv[i][0] == '-') {
      std::fprintf(stderr, "option inconnue : %s\n", argv[i]);
      return 2;
    } else if (srcPath.empty()) {
      srcPath = argv[i];
    } else {
      std::fprintf(stderr, "source en trop : %s\n", argv[i]);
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
  summary(program, bytes.size());
  return 0;
}
