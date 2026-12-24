// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Contenu ImGui des parametres (son, affichage, pad virtuel), partage entre apps.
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
  ImGui::Columns(2, "reglages", false);
  ImGui::SetColumnWidth(0, 350.f);
  ImGui::TextColored(accent, "SON");
  ImGui::Separator();
  ImGui::SetNextItemWidth(ImGui::GetColumnWidth() - 16.f);
  if (ImGui::SliderFloat("##master", &st.master, 0.f, 100.f, "Volume general : %.0f %%")) changed = true;
  ImGui::SetNextItemWidth(ImGui::GetColumnWidth() - 16.f);
  if (ImGui::SliderFloat("##sfx", &st.sfx, 0.f, 100.f, "Volume effets : %.0f %%")) changed = true;
  if (ImGui::Checkbox("Couper le son", &st.mute)) changed = true;
  ImGui::SameLine();
  ImGui::TextDisabled("Effectif : %d %%", int(st.effectiveGain(1.f) * 100.f + 0.5f));
  if (ImGui::Button("TESTER UN SON", ImVec2(180, 32))) testSound = true;
  ImGui::Spacing();
  ImGui::TextColored(accent, "AFFICHAGE");
  ImGui::Separator();
  if (ImGui::Checkbox("Afficher les FPS", &st.showFps)) changed = true;
  ImGui::NextColumn();
  ImGui::TextColored(accent, "COMMANDES");
  ImGui::Separator();
  ImGui::SetNextItemWidth(ImGui::GetColumnWidth() - 16.f);
  if (ImGui::SliderFloat("##padscale", &st.padScale, 70.f, 140.f, "Taille du pad virtuel : %.0f %%")) changed = true;
  if (ImGui::Checkbox("Mode gaucher (joystick a droite)", &st.padLeft)) changed = true;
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
  if (ImGui::Checkbox("Lissage image", &st.smooth)) changed = true;
  ImGui::SameLine();
  if (ImGui::Checkbox("Scanlines", &st.scanlines)) changed = true;
  if (ImGui::Checkbox("Afficher le pad en jeu", &st.showPad)) changed = true;
  ImGui::Columns(1);
  ImGui::TextColored(ok, "Reglages sauvegardes automatiquement.");
  return changed;
}

}  // namespace pyx
