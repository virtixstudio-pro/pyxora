// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre : synthese audio, mixage, fondus, boucles et evenements de zones.
#include <cmath>
#include <cstdio>

#include "gpx/audio.hpp"

using namespace gpx3;
namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void testSynthAndCues() {
  pyx::Sound s = synthSweep(200.f, 800.f, 0.2f, 0.5f);
  CHECK(s.valid() && s.rate == 16000 && s.channels == 1);
  CHECK(std::fabs(float(s.pcm.size()) - 0.2f * 16000.f) < 2.f);
  int peak = 0;
  for (int16_t v : s.pcm) peak = std::max(peak, std::abs(int(v)));
  CHECK(peak > 3000);

  pyx::Sound n = synthNoise(0.1f, 0.4f);
  CHECK(n.valid() && !n.pcm.empty());
  // Mixage sans ecrasement.
  pyx::Sound a = synthNote(440.f, 0.1f, 0.3f);
  pyx::Sound b = synthNote(660.f, 0.1f, 0.3f);
  pyx::Sound m = mixSounds({&a, &b});
  CHECK(m.pcm.size() == a.pcm.size());
  int diff = 0;
  for (size_t i = 0; i < m.pcm.size(); ++i)
    if (m.pcm[i] != a.pcm[i]) ++diff;
  CHECK(diff > 100);

  AudioDirector dir;
  for (int i = 0; i < int(AudioCue::Count); ++i)
    CHECK(dir.cueSound(AudioCue(i)).valid());
  CHECK(dir.musicSound(1).valid() && dir.musicSound(2).valid() && dir.musicSound(3).valid());
  CHECK(dir.ambienceSound(1).valid() && dir.ambienceSound(2).valid());
  CHECK(!dir.musicSound(0).valid() && !dir.ambienceSound(0).valid());
  CHECK(std::fabs(float(dir.musicSound(1).pcm.size()) - 4.f * 16000.f) < 2.f);
  for (int16_t v : dir.musicSound(2).pcm) CHECK(v >= -32768 && v <= 32767);
  CHECK(dir.musicSound(2).pcm != dir.musicSound(3).pcm);
}

void testLoopsAndFades() {
  AudioDirector dir;
  dir.play(AudioCue::Click, 0.8f);
  CHECK(dir.pending().size() == 1);
  CHECK(dir.pending()[0].bus == AudioBus::Sfx);
  CHECK(dir.pending()[0].cue == AudioCue::Click);
  dir.clearQueue();

  // Musique : fondu progressif puis boucle toutes les ~4 s.
  dir.setMusic(2, 0.5f);
  CHECK(dir.music() == 2);
  CHECK(dir.musicGain() == 0.f);
  dir.update(0.1f);
  CHECK(std::fabs(dir.musicGain() - 0.2f) < 0.01f);
  CHECK(!dir.pending().empty());
  CHECK(dir.pending()[0].bus == AudioBus::Music && dir.pending()[0].track == 2);
  CHECK(dir.pending()[0].volume > 0.1f);
  dir.clearQueue();
  for (int i = 0; i < 4; ++i) dir.update(0.1f);
  CHECK(std::fabs(dir.musicGain() - 1.f) < 0.01f);
  // Pas de nouvelle demande avant la fin de la tranche.
  CHECK(dir.pending().empty());
  for (int i = 0; i < 40; ++i) dir.update(0.1f);
  CHECK(!dir.pending().empty());
  float firstVol = dir.pending()[0].volume;
  dir.clearQueue();
  // Fondu de sortie : la boucle s'arrete une fois a zero.
  dir.setMusic(0, 0.4f);
  for (int i = 0; i < 5; ++i) dir.update(0.1f);
  CHECK(dir.musicGain() == 0.f);
  dir.clearQueue();
  for (int i = 0; i < 50; ++i) dir.update(0.1f);
  CHECK(dir.pending().empty());

  // Ambiance : piste et fondu independants.
  dir.setAmbience(1, 0.2f);
  dir.update(0.1f);
  dir.update(0.1f);
  CHECK(std::fabs(dir.ambienceGain() - 1.f) < 0.01f);
  bool sawAmb = false;
  for (const AudioRequest& r : dir.pending())
    if (r.bus == AudioBus::Ambience && r.track == 1) sawAmb = true;
  CHECK(sawAmb);
  // Musique coupee : aucune demande musique.
  for (const AudioRequest& r : dir.pending()) CHECK(r.bus != AudioBus::Music);
  (void)firstVol;
}

void testZoneEvents() {
  AudioDirector dir;
  ZoneEvent e;
  e.zone = 1;
  e.type = ZoneEventType::FreezeStarted;
  e.progress = 0.1f;
  dir.onZoneEvent(e);
  e.type = ZoneEventType::Crack; e.progress = 0.4f;
  dir.onZoneEvent(e);
  e.type = ZoneEventType::Frozen; e.progress = 1.f;
  dir.onZoneEvent(e);
  e.type = ZoneEventType::ThawStarted; e.progress = 0.95f;
  dir.onZoneEvent(e);
  e.type = ZoneEventType::Crystal; e.progress = 0.6f;
  dir.onZoneEvent(e);
  e.type = ZoneEventType::Thawed; e.progress = 0.f;
  dir.onZoneEvent(e);
  CHECK(dir.pending().size() == 6);
  CHECK(dir.pending()[0].cue == AudioCue::FreezeStart);
  CHECK(dir.pending()[1].cue == AudioCue::IceCrack);
  CHECK(dir.pending()[2].cue == AudioCue::Crystal);
  CHECK(dir.pending()[3].cue == AudioCue::ThawStart);
  CHECK(dir.pending()[4].cue == AudioCue::Crystal);
  CHECK(dir.pending()[5].cue == AudioCue::Pickup);
  // Le volume du crack depend de la progression.
  CHECK(dir.pending()[1].volume > dir.pending()[2].volume);
}

void testPacingAndLimits() {
  AudioDirector dir;
  dir.setMusic(1, 0.1f);
  dir.update(0.05f);
  dir.update(0.05f);
  dir.clearQueue();
  float elapsed = 0.f;
  int loops = 0;
  for (int i = 0; i < 100; ++i) {
    dir.update(0.1f);
    elapsed += 0.1f;
    for (const AudioRequest& r : dir.pending())
      if (r.bus == AudioBus::Music) ++loops;
    dir.clearQueue();
  }
  // 10 s : environ 2 ou 3 tranches de 4 s, pas une par frame.
  CHECK(loops >= 2 && loops <= 3);
  // dt anormal borne.
  dir.update(5.f);
  CHECK(dir.musicGain() <= 1.f);
  CHECK(dir.musicGain() >= 0.f);
}
}  // namespace

int main() {
  testSynthAndCues();
  testLoopsAndFades();
  testZoneEvents();
  testPacingAndLimits();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX Audio : synthese, fondus, boucles et evenements de zones OK\n");
  return 0;
}
