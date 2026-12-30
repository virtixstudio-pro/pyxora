// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Audio GPX : synthese locale, musique et ambiances en boucles non bloquantes,
// fondus, evenements de jeu et synchronisation avec le gel/degel des zones.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "gpx/zones.hpp"
#include "pyxora.hpp"

namespace gpx3 {

enum class AudioCue {
  Click = 0, Back, Confirm, Error, Step, Jump, Pickup, Hit,
  Crystal, IceCrack, FreezeStart, ThawStart, Transition,
  Count
};

enum class AudioBus { Sfx = 0, Music = 1, Ambience = 2 };

struct AudioRequest {
  AudioCue cue = AudioCue::Click;
  int track = 0;          // index de piste pour musique/ambiance
  float volume = 1.f;
  AudioBus bus = AudioBus::Sfx;
};

inline pyx::Sound synthNote(float hz, float seconds, float volume, int wave = 0, int rate = 16000) {
  pyx::Sound s;
  s.rate = rate;
  s.channels = 1;
  int n = std::max(1, int(seconds * rate));
  s.pcm.resize(size_t(n));
  for (int i = 0; i < n; ++i) {
    float t = float(i) / float(rate);
    float u = float(i) / float(n);
    float env = std::min(1.f, u / 0.03f) * std::min(1.f, (1.f - u) / 0.18f);
    float ph = 6.2831853f * hz * t;
    float v = wave == 1 ? (std::sin(ph) + 0.35f * std::sin(ph * 2.f) + 0.18f * std::sin(ph * 3.f))
                        : (wave == 2 ? std::sin(ph) * std::sin(ph * 0.5f) : std::sin(ph));
    s.pcm[size_t(i)] = int16_t(std::clamp(v * env * volume, -1.f, 1.f) * 32767.f);
  }
  return s;
}

inline pyx::Sound synthSweep(float hz0, float hz1, float seconds, float volume, int rate = 16000) {
  pyx::Sound s;
  s.rate = rate;
  s.channels = 1;
  int n = std::max(1, int(seconds * rate));
  s.pcm.resize(size_t(n));
  float phase = 0.f;
  for (int i = 0; i < n; ++i) {
    float u = float(i) / float(n);
    float hz = hz0 + (hz1 - hz0) * u;
    phase += 6.2831853f * hz / float(rate);
    float env = std::min(1.f, u / 0.04f) * std::min(1.f, (1.f - u) / 0.25f);
    float v = (std::sin(phase) * 0.8f + std::sin(phase * 2.03f) * 0.2f) * env * volume;
    s.pcm[size_t(i)] = int16_t(std::clamp(v, -1.f, 1.f) * 32767.f);
  }
  return s;
}

inline pyx::Sound synthNoise(float seconds, float volume, float decay = 5.f, int rate = 16000) {
  pyx::Sound s;
  s.rate = rate;
  s.channels = 1;
  int n = std::max(1, int(seconds * rate));
  s.pcm.resize(size_t(n));
  uint32_t rng = 0x1234ABCDu;
  float lp = 0.f;
  for (int i = 0; i < n; ++i) {
    float u = float(i) / float(n);
    rng = rng * 1664525u + 1013904223u;
    float white = float((rng >> 8) & 0xFFFF) / 32767.5f - 1.f;
    lp += (white - lp) * 0.35f;
    float env = std::min(1.f, u / 0.02f) * std::exp(-decay * u) * (1.f - u);
    s.pcm[size_t(i)] = int16_t(std::clamp(lp * env * volume, -1.f, 1.f) * 32767.f);
  }
  return s;
}

inline pyx::Sound mixSounds(const std::vector<const pyx::Sound*>& parts) {
  pyx::Sound out;
  if (parts.empty()) return out;
  out.rate = parts[0]->rate;
  out.channels = 1;
  size_t n = 0;
  for (const pyx::Sound* p : parts) n = std::max(n, p->pcm.size());
  out.pcm.assign(n, 0);
  for (size_t i = 0; i < n; ++i) {
    int32_t sum = 0;
    for (const pyx::Sound* p : parts)
      if (i < p->pcm.size()) sum += p->pcm[i];
    out.pcm[i] = int16_t(std::clamp(sum, -32768, 32767));
  }
  return out;
}

// Musique procedurale de 4 s : nappe + arpege, bouclee par tranches.
inline pyx::Sound makeMusicTrack(int id) {
  const int rate = 16000;
  const float length = 4.f;
  const int n = int(length * rate);
  std::vector<int32_t> mix(size_t(n), 0);
  auto addNote = [&](float hz, float start, float dur, float vol, int wave) {
    pyx::Sound s = synthNote(hz, dur, vol, wave, rate);
    int at = int(start * rate);
    for (size_t i = 0; i < s.pcm.size() && at + int(i) < n; ++i)
      if (at + int(i) >= 0) mix[size_t(at + int(i))] += s.pcm[i];
  };
  if (id == 1) {
    // Theme du menu : lent, feutre.
    const float pad[4] = {130.81f, 196.f, 261.63f, 329.63f};
    for (float hz : pad) addNote(hz, 0.f, 4.f, 0.07f, 2);
    const float arp[6] = {523.25f, 659.25f, 783.99f, 659.25f, 587.33f, 523.25f};
    for (int i = 0; i < 6; ++i) addNote(arp[i], 0.08f + float(i) * 0.66f, 0.55f, 0.10f, 1);
  } else if (id == 2) {
    // Theme de jeu : pulsation plus marquee.
    const float pad[3] = {110.f, 164.81f, 220.f};
    for (float hz : pad) addNote(hz, 0.f, 4.f, 0.06f, 1);
    const float arp[8] = {440.f, 523.25f, 659.25f, 523.25f, 392.f, 440.f, 523.25f, 659.25f};
    for (int i = 0; i < 8; ++i) addNote(arp[i], float(i) * 0.5f, 0.42f, 0.11f, 0);
  } else {
    // Theme 3D : plus ample.
    const float pad[4] = {98.f, 146.83f, 196.f, 293.66f};
    for (float hz : pad) addNote(hz, 0.f, 4.f, 0.075f, 2);
    const float arp[6] = {293.66f, 440.f, 587.33f, 880.f, 587.33f, 440.f};
    for (int i = 0; i < 6; ++i) addNote(arp[i], 0.12f + float(i) * 0.64f, 0.58f, 0.10f, 1);
  }
  pyx::Sound out;
  out.rate = rate;
  out.channels = 1;
  out.pcm.resize(size_t(n));
  for (int i = 0; i < n; ++i) {
    float fade = std::min(1.f, float(i) / (rate * 0.05f)) *
                 std::min(1.f, float(n - 1 - i) / (rate * 0.05f));
    out.pcm[size_t(i)] = int16_t(std::clamp(float(mix[size_t(i)]) * fade, -32768.f, 32767.f));
  }
  return out;
}

// Ambiance procedurale de 4 s : bourdon et souffle discret.
inline pyx::Sound makeAmbienceTrack(int id) {
  const int rate = 16000;
  const float length = 4.f;
  const int n = int(length * rate);
  pyx::Sound out;
  out.rate = rate;
  out.channels = 1;
  out.pcm.resize(size_t(n));
  uint32_t rng = 0x55AA1234u + uint32_t(id * 7919);
  float lp = 0.f;
  const float base = id == 2 ? 55.f : 65.41f;
  for (int i = 0; i < n; ++i) {
    float t = float(i) / float(rate);
    float u = float(i) / float(n);
    rng = rng * 1664525u + 1013904223u;
    float white = float((rng >> 8) & 0xFFFF) / 32767.5f - 1.f;
    lp += (white - lp) * 0.02f;
    float drift = 0.75f + 0.25f * std::sin(6.2831853f * t / length);
    float drone = std::sin(6.2831853f * base * t) * 0.14f +
                  std::sin(6.2831853f * base * 1.5f * t) * 0.07f;
    float breath = lp * 0.11f * (0.6f + 0.4f * std::sin(6.2831853f * t * 0.31f));
    float fade = std::min(1.f, u / 0.06f) * std::min(1.f, (1.f - u) / 0.06f);
    float v = (drone + breath) * drift * fade;
    out.pcm[size_t(i)] = int16_t(std::clamp(v, -1.f, 1.f) * 32767.f);
  }
  return out;
}

class AudioDirector {
 public:
  static constexpr int kTracks = 4;

  AudioDirector() { build(); }

  void build() {
    cues_[int(AudioCue::Click)] = synthNote(660.f, 0.05f, 0.22f);
    cues_[int(AudioCue::Back)] = synthSweep(520.f, 320.f, 0.10f, 0.20f);
    cues_[int(AudioCue::Confirm)] = synthNote(880.f, 0.14f, 0.24f, 1);
    cues_[int(AudioCue::Error)] = mixSounds({&(tmpA_ = synthNote(180.f, 0.22f, 0.26f)),
                                             &(tmpB_ = synthNote(142.f, 0.22f, 0.22f))});
    cues_[int(AudioCue::Step)] = synthNoise(0.06f, 0.18f, 9.f);
    cues_[int(AudioCue::Jump)] = synthSweep(280.f, 680.f, 0.16f, 0.22f);
    cues_[int(AudioCue::Pickup)] = synthSweep(700.f, 1500.f, 0.18f, 0.22f);
    cues_[int(AudioCue::Hit)] = synthNoise(0.20f, 0.34f, 6.f);
    cues_[int(AudioCue::Crystal)] = mixSounds({&(tmpA_ = synthNote(1760.f, 0.30f, 0.15f)),
                                               &(tmpB_ = synthNote(2093.f, 0.24f, 0.10f, 1))});
    cues_[int(AudioCue::IceCrack)] = synthNoise(0.26f, 0.30f, 4.f);
    cues_[int(AudioCue::FreezeStart)] = synthSweep(520.f, 130.f, 0.36f, 0.20f);
    cues_[int(AudioCue::ThawStart)] = synthSweep(180.f, 760.f, 0.32f, 0.20f);
    cues_[int(AudioCue::Transition)] = synthSweep(90.f, 220.f, 0.28f, 0.12f);
    for (int i = 1; i < kTracks; ++i) music_[size_t(i)] = makeMusicTrack(i);
    for (int i = 1; i < 3; ++i) ambience_[size_t(i)] = makeAmbienceTrack(i);
  }

  void update(float dt, bool active = true) {
    dt = std::clamp(dt, 0.f, 0.1f);
    auto approach = [&](float& v, float target, float fade) {
      float speed = fade > 0.001f ? dt / fade : 1.f;
      v += std::clamp(target - v, -speed, speed);
      if (std::fabs(target - v) < 0.002f) v = target;
    };
    approach(musicGain_, musicTarget_, musicFade_);
    approach(ambienceGain_, ambienceTarget_, ambienceFade_);
    if (!active) return;
    if (musicTrack_ > 0 && musicGain_ > 0.01f) {
      musicTimer_ -= dt;
      if (musicTimer_ <= 0.f) {
        musicTimer_ = std::max(0.5f, musicLength_ - 0.12f);
        AudioRequest r;
        r.bus = AudioBus::Music;
        r.track = musicTrack_;
        r.volume = musicGain_ * 0.75f;
        queue_.push_back(r);
      }
    } else {
      musicTimer_ = 0.f;
    }
    if (ambienceTrack_ > 0 && ambienceGain_ > 0.01f) {
      ambienceTimer_ -= dt;
      if (ambienceTimer_ <= 0.f) {
        ambienceTimer_ = std::max(0.5f, ambienceLength_ - 0.12f);
        AudioRequest r;
        r.bus = AudioBus::Ambience;
        r.track = ambienceTrack_;
        r.volume = ambienceGain_ * 0.7f;
        queue_.push_back(r);
      }
    } else {
      ambienceTimer_ = 0.f;
    }
  }

  void setMusic(int id, float fade = 0.6f) {
    id = std::clamp(id, 0, kTracks - 1);
    if (id == musicTrack_) return;
    musicTrack_ = id;
    musicFade_ = std::max(0.05f, fade);
    musicTarget_ = id > 0 ? 1.f : 0.f;
    if (id > 0 && musicGain_ <= 0.01f) musicGain_ = 0.f;
    if (id == 0 && musicGain_ <= 0.01f) musicTimer_ = 0.f;
  }
  void setAmbience(int id, float fade = 0.8f) {
    id = std::clamp(id, 0, 2);
    if (id == ambienceTrack_) return;
    ambienceTrack_ = id;
    ambienceFade_ = std::max(0.05f, fade);
    ambienceTarget_ = id > 0 ? 1.f : 0.f;
  }

  void play(AudioCue c, float volume = 1.f) {
    AudioRequest r;
    r.cue = c;
    r.bus = AudioBus::Sfx;
    r.volume = std::clamp(volume, 0.f, 1.5f);
    queue_.push_back(r);
  }

  void onZoneEvent(const ZoneEvent& e) {
    float boost = 0.75f + 0.25f * std::clamp(e.progress, 0.f, 1.f);
    switch (e.type) {
      case ZoneEventType::FreezeStarted: play(AudioCue::FreezeStart, 0.75f); break;
      case ZoneEventType::Crack: play(AudioCue::IceCrack, boost); break;
      case ZoneEventType::Frozen: play(AudioCue::Crystal, 0.55f); break;
      case ZoneEventType::ThawStarted: play(AudioCue::ThawStart, 0.75f); break;
      case ZoneEventType::Crystal: play(AudioCue::Crystal, boost); break;
      case ZoneEventType::Thawed: play(AudioCue::Pickup, 0.45f); break;
    }
  }

  // Envoie les demandes en attente vers la sortie audio (sans bloquer).
  void flush(pyx::Pyxora& g) {
    for (const AudioRequest& r : queue_) {
      if (r.bus == AudioBus::Sfx) {
        const pyx::Sound& s = cues_[int(r.cue)];
        if (s.valid()) g.play(s, r.volume, 0);
      } else if (r.bus == AudioBus::Music) {
        if (r.track > 0 && r.track < kTracks && music_[size_t(r.track)].valid())
          g.play(music_[size_t(r.track)], r.volume, 1);
      } else {
        if (r.track > 0 && r.track < 3 && ambience_[size_t(r.track)].valid())
          g.play(ambience_[size_t(r.track)], r.volume, 2);
      }
    }
    queue_.clear();
  }

  void clearQueue() { queue_.clear(); }
  const std::vector<AudioRequest>& pending() const { return queue_; }
  int music() const { return musicTrack_; }
  int ambience() const { return ambienceTrack_; }
  float musicGain() const { return musicGain_; }
  float ambienceGain() const { return ambienceGain_; }
  float musicLength() const { return musicLength_; }
  float ambienceLength() const { return ambienceLength_; }
  const pyx::Sound& cueSound(AudioCue c) const { return cues_[int(c)]; }
  const pyx::Sound& musicSound(int i) const { return music_[size_t(std::clamp(i, 0, kTracks - 1))]; }
  const pyx::Sound& ambienceSound(int i) const { return ambience_[size_t(std::clamp(i, 0, 2))]; }

 private:
  std::array<pyx::Sound, size_t(AudioCue::Count)> cues_;
  std::array<pyx::Sound, kTracks> music_;
  std::array<pyx::Sound, 3> ambience_;
  pyx::Sound tmpA_, tmpB_;
  std::vector<AudioRequest> queue_;
  int musicTrack_ = 0, ambienceTrack_ = 0;
  float musicGain_ = 0.f, musicTarget_ = 0.f, musicFade_ = 0.6f, musicTimer_ = 0.f;
  float ambienceGain_ = 0.f, ambienceTarget_ = 0.f, ambienceFade_ = 0.8f, ambienceTimer_ = 0.f;
  float musicLength_ = 4.f, ambienceLength_ = 4.f;
};

}  // namespace gpx3
