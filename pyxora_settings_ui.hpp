// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Contenu ImGui des parametres (son, affichage, qualite, commandes, fichiers).
#pragma once

#include "pyxora_imgui.hpp"
#include "pyxora_settings.hpp"

namespace pyx {

// Dessine les controles dans la fenetre ImGui courante.
// Renvoie true si un reglage a change ; testSound passe a true si demande.
inline bool settingsBody(Settings& st, bool& testSound) {
  bool changed = false;
  const ImVec4 accent(0.38f, 0.58f, 1.00f, 1.00f);
  const ImVec4 ok(0.47f, 0.86f, 0.59f, 1.00f);
  auto slider = [&](const char* id, float* v, float lo, float hi, const char* fmt) {
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 8.f);
    if (ImGui::SliderFloat(id, v, lo, hi, fmt)) changed = true;
  };
  if (!ImGui::BeginTabBar("params_tabs")) return changed;

  if (ImGui::BeginTabItem("AUDIO")) {
    ImGui::TextColored(accent, "MIXAGE");
    ImGui::Separator();
    slider("##master", &st.master, 0.f, 100.f, "Volume general : %.0f %%");
    slider("##music", &st.music, 0.f, 100.f, "Musique : %.0f %%");
    slider("##sfx", &st.sfx, 0.f, 100.f, "Effets : %.0f %%");
    slider("##ambience", &st.ambience, 0.f, 100.f, "Ambiances : %.0f %%");
    if (ImGui::Checkbox("Couper tout le son", &st.mute)) changed = true;
    ImGui::TextDisabled("Gain effets effectif : %d %%   musique : %d %%",
                        int(st.effectiveGain(1.f) * 100.f + 0.5f),
                        int(st.effectiveMusicGain(1.f) * 100.f + 0.5f));
    if (ImGui::Button("TESTER UN SON", ImVec2(180, 32))) testSound = true;
    ImGui::Spacing();
    ImGui::TextColored(accent, "SORTIE");
    ImGui::Separator();
    if (ImGui::RadioButton("Automatique", st.audioDevice == 0)) { st.audioDevice = 0; changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("Haut-parleur", st.audioDevice == 1)) { st.audioDevice = 1; changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("Casque", st.audioDevice == 2)) { st.audioDevice = 2; changed = true; }
    ImGui::TextDisabled("Le routage est applique par la plateforme audio.");
    ImGui::EndTabItem();
  }

  if (ImGui::BeginTabItem("AFFICHAGE")) {
    ImGui::TextColored(accent, "PROFIL DE QUALITE");
    ImGui::Separator();
    if (ImGui::RadioButton("ECONOMIE", st.quality == 0)) { st.applyQuality(0); changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("EQUILIBRE", st.quality == 1)) { st.applyQuality(1); changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("ULTRA", st.quality == 2)) { st.applyQuality(2); changed = true; }
    ImGui::Spacing();
    ImGui::TextColored(accent, "FRAMEBUFFER");
    ImGui::Separator();
    if (ImGui::Checkbox("Afficher les FPS reels", &st.showFps)) changed = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("V-Sync", &st.vsync)) changed = true;
    if (ImGui::RadioButton("30 FPS", st.fpsLimit == 30)) { st.fpsLimit = 30; changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("60 FPS", st.fpsLimit == 60)) { st.fpsLimit = 60; changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("120 FPS", st.fpsLimit == 120)) { st.fpsLimit = 120; changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("144 FPS", st.fpsLimit == 144)) { st.fpsLimit = 144; changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("ILLIMITE", st.fpsLimit == 0)) { st.fpsLimit = 0; changed = true; }
    ImGui::TextColored(accent, "RENDU 3D NATIF");
    ImGui::Separator();
    if (ImGui::RadioButton("480x270", st.internalRes == 0)) { st.internalRes = 0; changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("720x405", st.internalRes == 1)) { st.internalRes = 1; changed = true; }
    ImGui::SameLine();
    if (ImGui::RadioButton("960x540", st.internalRes == 2)) { st.internalRes = 2; changed = true; }
    if (ImGui::Checkbox("Textures", &st.textures)) changed = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Ombres", &st.shadows)) changed = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Particules", &st.effects)) changed = true;
    if (ImGui::Checkbox("Resolution dynamique", &st.dynamicRes)) changed = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Lissage 2D", &st.smooth)) changed = true;
    ImGui::SameLine();
    if (ImGui::Checkbox("Scanlines", &st.scanlines)) changed = true;
    slider("##lod", &st.lod, 50.f, 150.f, "Distance LOD : %.0f %%");
    ImGui::EndTabItem();
  }

  if (ImGui::BeginTabItem("COMMANDES")) {
    ImGui::TextColored(accent, "TACTILE ET JOYSTICK");
    ImGui::Separator();
    slider("##padscale", &st.padScale, 70.f, 140.f, "Taille du pad virtuel : %.0f %%");
    slider("##sens", &st.sensitivity, 50.f, 200.f, "Sensibilite : %.0f %%");
    if (ImGui::Checkbox("Mode gaucher (joystick a droite)", &st.padLeft)) changed = true;
    if (ImGui::Checkbox("Inverser axe vertical", &st.invertY)) changed = true;
    if (ImGui::Checkbox("Afficher le pad en jeu", &st.showPad)) changed = true;
    ImGui::Spacing();
    ImGui::TextColored(accent, "EMULATEUR GPX");
    ImGui::Separator();
    for (int v = 1; v <= 3; ++v) {
      char lab[16];
      std::snprintf(lab, sizeof lab, "%dx", v);
      if (ImGui::RadioButton(lab, st.speed == v)) { st.speed = v; changed = true; }
      if (v < 3) ImGui::SameLine();
    }
    ImGui::SameLine();
    ImGui::TextDisabled("vitesse");
    ImGui::TextDisabled("Les reglages du pad s'appliquent immediatement en jeu.");
    ImGui::EndTabItem();
  }

  if (ImGui::BeginTabItem("FICHIERS")) {
    ImGui::TextColored(accent, "SAUVEGARDES");
    ImGui::Separator();
    if (ImGui::Checkbox("Sauvegarde automatique", &st.autoSave)) changed = true;
    if (ImGui::Checkbox("Miniatures des sauvegardes", &st.saveThumbs)) changed = true;
    ImGui::Spacing();
    ImGui::TextColored(accent, "CAPTURES ET DIAGNOSTIC");
    ImGui::Separator();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 8.f);
    if (ImGui::SliderInt("##photoscale", &st.photoScale, 1, 3, "Echelle des captures : %d x"))
      changed = true;
    if (ImGui::Checkbox("Diagnostic a l'ecran", &st.debugInfo)) changed = true;
    ImGui::TextDisabled("Les sauvegardes sont verifiees et ecrites de facon atomique.");
    ImGui::EndTabItem();
  }

  ImGui::EndTabBar();
  ImGui::TextColored(ok, "Reglages sauvegardes automatiquement.");
  return changed;
}

}  // namespace pyx
