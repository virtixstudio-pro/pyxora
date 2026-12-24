// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Passerelle ImGui : initialise Dear ImGui (copie locale third_party/imgui)
// et le dessine dans le Canvas logiciel de Pyxora, sans backend GPU.
#pragma once

#include "pyxora.hpp"
#include "third_party/imgui/imgui.h"

namespace pyx {

// Prepare la frame ImGui (entrees souris/tactile, taille, delta temps).
void imguiBegin(Pyxora& g);
// Appelle ImGui::Render() puis rasterise les commandes dans le canvas.
void imguiRender(Pyxora& g);
// Libere le contexte ImGui (utile pour les tests headless).
void imguiShutdown();

}  // namespace pyx
