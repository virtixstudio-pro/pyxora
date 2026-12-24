// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Backend ImGui logiciel : copie les textures demandees par ImGui 1.92
// (atlas de police RGBA) et rasterise les triangles ImDrawData dans Canvas.
#include "pyxora_imgui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace pyx {

namespace {

struct TexCache {
  int w = 0, h = 0;
  std::vector<uint8_t> rgba;
};

std::unordered_map<unsigned long long, TexCache> g_tex;
bool g_failed = false;

unsigned long long texKey(ImTextureID id) { return (unsigned long long)(uintptr_t)id; }

void initStyle() {
  ImGui::StyleColorsDark();
  ImGuiStyle& st = ImGui::GetStyle();
  st.WindowRounding = 10.f;
  st.ChildRounding = 8.f;
  st.FrameRounding = 6.f;
  st.PopupRounding = 10.f;
  st.GrabRounding = 6.f;
  st.ScrollbarRounding = 8.f;
  st.WindowBorderSize = 1.f;
  st.FrameBorderSize = 0.f;
  st.WindowPadding = ImVec2(16, 12);
  st.FramePadding = ImVec2(9, 5);
  st.ItemSpacing = ImVec2(9, 6);
  st.ItemInnerSpacing = ImVec2(7, 5);
  st.FontSizeBase = 15.f;   // police vectorielle nette (ImGui 1.92)
  st.FontScaleMain = 1.0f;
  st.ScaleAllSizes(1.0f);
  ImVec4* c = st.Colors;
  c[ImGuiCol_WindowBg] = ImVec4(0.094f, 0.110f, 0.173f, 0.98f);
  c[ImGuiCol_PopupBg] = ImVec4(0.075f, 0.090f, 0.145f, 0.99f);
  c[ImGuiCol_TitleBg] = ImVec4(0.055f, 0.065f, 0.105f, 1.00f);
  c[ImGuiCol_TitleBgActive] = ImVec4(0.075f, 0.090f, 0.145f, 1.00f);
  c[ImGuiCol_Border] = ImVec4(0.22f, 0.25f, 0.36f, 1.00f);
  c[ImGuiCol_FrameBg] = ImVec4(0.155f, 0.175f, 0.250f, 1.00f);
  c[ImGuiCol_FrameBgHovered] = ImVec4(0.20f, 0.23f, 0.33f, 1.00f);
  c[ImGuiCol_FrameBgActive] = ImVec4(0.24f, 0.28f, 0.40f, 1.00f);
  c[ImGuiCol_Button] = ImVec4(0.17f, 0.20f, 0.29f, 1.00f);
  c[ImGuiCol_ButtonHovered] = ImVec4(0.24f, 0.30f, 0.46f, 1.00f);
  c[ImGuiCol_ButtonActive] = ImVec4(0.38f, 0.58f, 1.00f, 1.00f);
  c[ImGuiCol_Header] = ImVec4(0.20f, 0.26f, 0.42f, 1.00f);
  c[ImGuiCol_HeaderHovered] = ImVec4(0.28f, 0.36f, 0.56f, 1.00f);
  c[ImGuiCol_HeaderActive] = ImVec4(0.38f, 0.58f, 1.00f, 1.00f);
  c[ImGuiCol_CheckMark] = ImVec4(0.47f, 0.84f, 0.60f, 1.00f);
  c[ImGuiCol_SliderGrab] = ImVec4(0.38f, 0.58f, 1.00f, 1.00f);
  c[ImGuiCol_SliderGrabActive] = ImVec4(0.56f, 0.72f, 1.00f, 1.00f);
  c[ImGuiCol_Separator] = ImVec4(0.24f, 0.27f, 0.38f, 0.80f);
  c[ImGuiCol_Text] = ImVec4(0.925f, 0.937f, 0.965f, 1.00f);
  c[ImGuiCol_TextDisabled] = ImVec4(0.55f, 0.58f, 0.66f, 1.00f);
}

void ensureContext(Pyxora& g) {
  if (ImGui::GetCurrentContext() || g_failed) return;
  ImGui::CreateContext();
  if (!ImGui::GetCurrentContext()) {
    g_failed = true;
    return;
  }
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.LogFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  io.DisplaySize = ImVec2(float(g.width()), float(g.height()));
  io.DeltaTime = 1.f / 60.f;
  initStyle();
}

void syncTextures(ImDrawData* dd) {
  if (!dd || !dd->Textures) return;
  for (ImTextureData* td : *dd->Textures) {
    if (!td) continue;
    if (td->Status == ImTextureStatus_WantCreate || td->Status == ImTextureStatus_WantUpdates) {
      unsigned long long id = (unsigned long long)(td->UniqueID + 1);
      TexCache& tc = g_tex[id];
      tc.w = td->Width;
      tc.h = td->Height;
      tc.rgba.assign(size_t(td->Width) * td->Height * 4, 0);
      const unsigned char* src = static_cast<const unsigned char*>(td->GetPixels());
      if (src) {
        if (td->Format == ImTextureFormat_RGBA32) {
          std::copy(src, src + size_t(td->Width) * td->Height * 4, tc.rgba.begin());
        } else {
          // Alpha8 : reproduit en blanc + alpha.
          for (int i = 0; i < td->Width * td->Height; ++i) {
            tc.rgba[size_t(i) * 4 + 0] = 255;
            tc.rgba[size_t(i) * 4 + 1] = 255;
            tc.rgba[size_t(i) * 4 + 2] = 255;
            tc.rgba[size_t(i) * 4 + 3] = src[i];
          }
        }
      }
      td->SetTexID((ImTextureID)(uintptr_t)id);
      td->SetStatus(ImTextureStatus_OK);
    } else if (td->Status == ImTextureStatus_WantDestroy) {
      unsigned long long id = (unsigned long long)(td->UniqueID + 1);
      g_tex.erase(id);
      td->SetTexID(ImTextureID_Invalid);
      td->SetStatus(ImTextureStatus_Destroyed);
    }
  }
}

inline uint8_t toByte(float v) {
  int i = int(v + 0.5f);
  return uint8_t(std::clamp(i, 0, 255));
}

inline void sampleBilinear(const TexCache& t, float u, float v, uint8_t out[4]) {
  if (t.w <= 0 || t.h <= 0 || t.rgba.empty()) {
    out[0] = out[1] = out[2] = 255;
    out[3] = 0;
    return;
  }
  float fx = u * t.w - 0.5f, fy = v * t.h - 0.5f;
  int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
  float tx = fx - x0, ty = fy - y0;
  int x1 = x0 + 1, y1 = y0 + 1;
  x0 = std::clamp(x0, 0, t.w - 1); x1 = std::clamp(x1, 0, t.w - 1);
  y0 = std::clamp(y0, 0, t.h - 1); y1 = std::clamp(y1, 0, t.h - 1);
  const uint8_t* p00 = &t.rgba[(size_t(y0) * t.w + x0) * 4];
  const uint8_t* p10 = &t.rgba[(size_t(y0) * t.w + x1) * 4];
  const uint8_t* p01 = &t.rgba[(size_t(y1) * t.w + x0) * 4];
  const uint8_t* p11 = &t.rgba[(size_t(y1) * t.w + x1) * 4];
  float w00 = (1 - tx) * (1 - ty), w10 = tx * (1 - ty), w01 = (1 - tx) * ty, w11 = tx * ty;
  for (int k = 0; k < 4; ++k)
    out[k] = toByte(p00[k] * w00 + p10[k] * w10 + p01[k] * w01 + p11[k] * w11);
}

inline void drawTriangle(Canvas& cv, const ImDrawVert& a, const ImDrawVert& b, const ImDrawVert& c,
                         const TexCache* tex, float ox, float oy, int clipX0, int clipY0, int clipX1,
                         int clipY1) {
  float ax = a.pos.x + ox, ay = a.pos.y + oy;
  float bx = b.pos.x + ox, by = b.pos.y + oy;
  float cx = c.pos.x + ox, cy = c.pos.y + oy;
  float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
  if (std::fabs(area) < 0.0001f) return;
  float minX = std::min(ax, std::min(bx, cx));
  float maxX = std::max(ax, std::max(bx, cx));
  float minY = std::min(ay, std::min(by, cy));
  float maxY = std::max(ay, std::max(by, cy));
  int x0 = std::max(clipX0, int(std::floor(minX)));
  int x1 = std::min(clipX1 - 1, int(std::ceil(maxX)));
  int y0 = std::max(clipY0, int(std::floor(minY)));
  int y1 = std::min(clipY1 - 1, int(std::ceil(maxY)));
  if (x0 > x1 || y0 > y1) return;
  float inv = 1.f / area;
  int cr = int(a.col & 255), cg = int((a.col >> 8) & 255), cb = int((a.col >> 16) & 255),
      ca = int((a.col >> 24) & 255);
  int dr = int(b.col & 255), dg = int((b.col >> 8) & 255), db = int((b.col >> 16) & 255),
      da = int((b.col >> 24) & 255);
  int er = int(c.col & 255), eg = int((c.col >> 8) & 255), eb = int((c.col >> 16) & 255),
      ea = int((c.col >> 24) & 255);
  for (int y = y0; y <= y1; ++y) {
    float py = float(y) + 0.5f;
    for (int x = x0; x <= x1; ++x) {
      float px = float(x) + 0.5f;
      float w0 = ((bx - px) * (cy - py) - (by - py) * (cx - px)) * inv;
      float w1 = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) * inv;
      float w2 = 1.f - w0 - w1;
      if (w0 < -0.0001f || w1 < -0.0001f || w2 < -0.0001f) continue;
      float u = a.uv.x * w0 + b.uv.x * w1 + c.uv.x * w2;
      float v = a.uv.y * w0 + b.uv.y * w1 + c.uv.y * w2;
      uint8_t tc[4] = {255, 255, 255, 255};
      if (tex) sampleBilinear(*tex, u, v, tc);
      if (tc[3] == 0) continue;
      int r = (cr * w0 + dr * w1 + er * w2);
      int g = (cg * w0 + dg * w1 + eg * w2);
      int b = (cb * w0 + db * w1 + eb * w2);
      int al = (ca * w0 + da * w1 + ea * w2);
      r = r * int(tc[0]) / 255;
      g = g * int(tc[1]) / 255;
      b = b * int(tc[2]) / 255;
      al = al * int(tc[3]) / 255;
      if (al <= 0) continue;
      cv.pixel(x, y, Color{uint8_t(std::clamp(r, 0, 255)), uint8_t(std::clamp(g, 0, 255)),
                           uint8_t(std::clamp(b, 0, 255)), uint8_t(std::clamp(al, 0, 255))});
    }
  }
}

}  // namespace

void imguiBegin(Pyxora& g) {
  ensureContext(g);
  if (!ImGui::GetCurrentContext()) return;
  ImGuiIO& io = ImGui::GetIO();
  io.DisplaySize = ImVec2(float(g.width()), float(g.height()));
  io.DeltaTime = std::max(0.0001f, g.dt());
  io.AddMousePosEvent(g.mouseX(), g.mouseY());
  io.AddMouseButtonEvent(0, g.mouseDown(0));
  ImGui::NewFrame();
}

void imguiRender(Pyxora& g) {
  if (!ImGui::GetCurrentContext()) return;
  ImGui::Render();
  ImDrawData* dd = ImGui::GetDrawData();
  Canvas* cv = g.canvas();
  if (!dd || !cv) return;
  syncTextures(dd);
  const float ox = dd->DisplayPos.x, oy = dd->DisplayPos.y;
  for (int n = 0; n < dd->CmdListsCount; ++n) {
    const ImDrawList* dl = dd->CmdLists[n];
    const ImDrawVert* vtx = dl->VtxBuffer.Data;
    const ImDrawIdx* idx = dl->IdxBuffer.Data;
    for (const ImDrawCmd& cmd : dl->CmdBuffer) {
      if (cmd.UserCallback) continue;
      int cx0 = std::clamp(int(std::floor(cmd.ClipRect.x)), 0, cv->w());
      int cy0 = std::clamp(int(std::floor(cmd.ClipRect.y)), 0, cv->h());
      int cx1 = std::clamp(int(std::ceil(cmd.ClipRect.z)), 0, cv->w());
      int cy1 = std::clamp(int(std::ceil(cmd.ClipRect.w)), 0, cv->h());
      if (cx0 >= cx1 || cy0 >= cy1) continue;
      const TexCache* tex = nullptr;
      auto it = g_tex.find(texKey(cmd.GetTexID()));
      if (it != g_tex.end()) tex = &it->second;
      const ImDrawIdx* p = idx + cmd.IdxOffset;
      for (unsigned int i = 0; i + 2 < cmd.ElemCount; i += 3) {
        const ImDrawVert& a = vtx[p[i + 0] + cmd.VtxOffset];
        const ImDrawVert& b = vtx[p[i + 1] + cmd.VtxOffset];
        const ImDrawVert& c = vtx[p[i + 2] + cmd.VtxOffset];
        drawTriangle(*cv, a, b, c, tex, ox, oy, cx0, cy0, cx1, cy1);
      }
    }
  }
}

void imguiShutdown() {
  if (ImGui::GetCurrentContext()) ImGui::DestroyContext();
  g_tex.clear();
  g_failed = false;
}

}  // namespace pyx
