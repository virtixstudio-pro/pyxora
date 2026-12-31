// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Test de la telemetrie materielle : lecture sysfs batterie et temperatures.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <sys/stat.h>

#include "pyxora.hpp"

namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void put(const std::string& path, const char* text) {
  std::ofstream f(path, std::ios::binary);
  f << text;
}

void mkdirs(const std::string& path) {
  std::string cur;
  for (size_t i = 0; i < path.size(); ++i) {
    cur.push_back(path[i]);
    if (path[i] == '/' && cur.size() > 1) ::mkdir(cur.c_str(), 0755);
  }
  ::mkdir(cur.c_str(), 0755);
}
}  // namespace

int main() {
  const std::string root = "/tmp/gpx_test_sysfs";
  std::system(("rm -rf " + root).c_str());
  const std::string bat = root + "/class/power_supply/battery";
  const std::string th = root + "/class/thermal/thermal_zone0";
  mkdirs(bat);
  mkdirs(th);
  put(bat + "/temp", "372\n");
  put(bat + "/capacity", "82\n");
  put(bat + "/current_now", "-450000\n");
  put(bat + "/voltage_now", "4200000\n");
  put(th + "/temp", "45000\n");
  put(th + "/type", "cpu-0\n");

  pyx::DeviceStats d = pyx::readSysfsTelemetry(root);
  CHECK(d.batteryOk);
  CHECK(d.thermalOk);
  CHECK(std::fabs(d.batteryTempC - 37.2f) < 0.05f);
  CHECK(std::fabs(d.batteryPct - 82.f) < 0.05f);
  CHECK(std::fabs(d.currentMa + 450.f) < 1.f);
  CHECK(std::fabs(d.voltageV - 4.2f) < 0.05f);
  CHECK(std::fabs(d.powerW - 1.89f) < 0.05f);
  CHECK(std::fabs(d.cpuTempC - 45.f) < 0.05f);

  // Repli : dossier vide -> capteurs indisponibles, aucune valeur inventee.
  pyx::DeviceStats none = pyx::readSysfsTelemetry("/tmp/gpx_test_sysfs_vide");
  CHECK(!none.batteryOk);
  CHECK(!none.thermalOk);
  CHECK(none.batteryTempC < 0.f);
  CHECK(none.cpuTempC < 0.f);

  std::system(("rm -rf " + root).c_str());
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("telemetrie batterie et temperature OK\n");
  return 0;
}
