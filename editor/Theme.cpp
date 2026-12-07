// (c) Eduardo Doria and contributors
// SPDX-License-Identifier: MIT

#include "Theme.h"

#include "imgui_internal.h"

namespace {

ImGuiStyle g_baseStyle;
bool g_hasBaseStyle = false;
float g_appliedDpiScale = 0.0f;
// Editor Settings > UI Scale, on top of the monitor DPI
float g_uiScale = 1.0f;
bool g_playModeTint = false;

// Unity dark skin swatch, 0xRRGGBB.
ImVec4 hex(unsigned int rgb, float alpha = 1.0f) {
    return ImVec4(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, alpha);
}

// Surfaces that take the play-mode tint. Text, accents and the selection keep
// their colour so the editor stays readable, as with Unity's tint.
const ImGuiCol_ kTintedColors[] = {
    ImGuiCol_WindowBg, ImGuiCol_PopupBg, ImGuiCol_Border,
    ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive,
    ImGuiCol_TitleBg, ImGuiCol_TitleBgActive, ImGuiCol_TitleBgCollapsed, ImGuiCol_MenuBarBg,
    ImGuiCol_ScrollbarBg, ImGuiCol_Button, ImGuiCol_ButtonHovered, ImGuiCol_ButtonActive,
    ImGuiCol_Separator, ImGuiCol_Tab, ImGuiCol_TabHovered, ImGuiCol_TabSelected,
    ImGuiCol_TabDimmed, ImGuiCol_TabDimmedSelected, ImGuiCol_TabDimmedSelectedOverline,
    ImGuiCol_DockingEmptyBg, ImGuiCol_TableHeaderBg, ImGuiCol_TableBorderStrong, ImGuiCol_TableBorderLight,
};

ImVec4 tinted(const ImVec4& c, const ImVec4& tint) {
    return ImVec4(c.x * tint.x, c.y * tint.y, c.z * tint.z, c.w);
}

// Custom surface colours (Theme::Colors) that take the tint, with their
// untinted values captured by apply().
using ThemeColors = jasperengine::editor::Theme::Colors;
ImVec4* const kTintedCustomColors[] = {
    &ThemeColors::ToolbarBackground, &ThemeColors::ToolbarBorder, &ThemeColors::RowBackgroundAlt,
    &ThemeColors::FoldoutHeader, &ThemeColors::FoldoutHeaderHovered, &ThemeColors::FoldoutHeaderActive,
    &ThemeColors::FileCardBackground, &ThemeColors::FileCardBackgroundHovered, &ThemeColors::filenameLabel,
    &ThemeColors::NestedHeader, &ThemeColors::NestedHeaderHovered, &ThemeColors::NestedHeaderActive,
    &ThemeColors::ButtonActivated, &ThemeColors::SelectionUnfocused,
};
constexpr size_t kTintedCustomCount = sizeof(kTintedCustomColors) / sizeof(kTintedCustomColors[0]);
ImVec4 g_baseCustomColors[kTintedCustomCount];

// Rebuilds the style colours from the untinted base, tinted if play mode is on.
void applyPlayModeTint(ImGuiStyle& style) {
    for (int i = 0; i < ImGuiCol_COUNT; i++) {
        style.Colors[i] = g_baseStyle.Colors[i];
    }
    for (size_t i = 0; i < kTintedCustomCount; i++) {
        *kTintedCustomColors[i] = g_baseCustomColors[i];
    }
    if (!g_playModeTint) {
        return;
    }
    const ImVec4& tint = ThemeColors::PlayModeTint;
    for (ImGuiCol_ idx : kTintedColors) {
        style.Colors[idx] = tinted(style.Colors[idx], tint);
    }
    for (size_t i = 0; i < kTintedCustomCount; i++) {
        *kTintedCustomColors[i] = tinted(g_baseCustomColors[i], tint);
    }
}

}

ImVec4 jasperengine::editor::Theme::Colors::ButtonActivated;
ImVec4 jasperengine::editor::Theme::Colors::IconButtonHovered;
ImVec4 jasperengine::editor::Theme::Colors::IconButtonActive;
ImVec4 jasperengine::editor::Theme::Colors::FileCardBackground;
ImVec4 jasperengine::editor::Theme::Colors::FileCardBackgroundHovered;
ImVec4 jasperengine::editor::Theme::Colors::SubtleText;
ImVec4 jasperengine::editor::Theme::Colors::filenameLabel;
ImVec4 jasperengine::editor::Theme::Colors::ExtEntityButton;
ImVec4 jasperengine::editor::Theme::Colors::ExtEntityButtonHovered;
ImVec4 jasperengine::editor::Theme::Colors::ExtEntityButtonActive;
ImVec4 jasperengine::editor::Theme::Colors::NestedHeader;
ImVec4 jasperengine::editor::Theme::Colors::NestedHeaderHovered;
ImVec4 jasperengine::editor::Theme::Colors::NestedHeaderActive;
ImVec4 jasperengine::editor::Theme::Colors::DisabledGreenText;
ImVec4 jasperengine::editor::Theme::Colors::ChildSceneText;
ImVec4 jasperengine::editor::Theme::Colors::SubSelectionText;
ImVec4 jasperengine::editor::Theme::Colors::WarningText;
ImVec4 jasperengine::editor::Theme::Colors::Selection;
ImVec4 jasperengine::editor::Theme::Colors::SelectionUnfocused;
ImVec4 jasperengine::editor::Theme::Colors::FoldoutHeader;
ImVec4 jasperengine::editor::Theme::Colors::FoldoutHeaderHovered;
ImVec4 jasperengine::editor::Theme::Colors::FoldoutHeaderActive;
ImVec4 jasperengine::editor::Theme::Colors::ToolbarBackground;
ImVec4 jasperengine::editor::Theme::Colors::ToolbarBorder;
ImVec4 jasperengine::editor::Theme::Colors::PrefabText;
ImVec4 jasperengine::editor::Theme::Colors::PrefabTextMuted;
ImVec4 jasperengine::editor::Theme::Colors::ErrorText;
ImVec4 jasperengine::editor::Theme::Colors::LogIcon;
ImVec4 jasperengine::editor::Theme::Colors::RowBackgroundAlt;
ImVec4 jasperengine::editor::Theme::Colors::PlayModeTint;
ImVec4 jasperengine::editor::Theme::Colors::PhysicsAccent;
ImVec4 jasperengine::editor::Theme::Colors::PhysicsAccentHovered;
ImVec4 jasperengine::editor::Theme::Colors::AnimationAudio;
ImVec4 jasperengine::editor::Theme::Colors::AnimationSnapshot;

void jasperengine::editor::Theme::apply() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    // Forja 3D: the Forja 2D look. Near-black panels, black outlines, mint and blue accents.
    const ImVec4 panel     = hex(0x1C1C1E); // panel background (Forja "sheet")
    const ImVec4 darkStrip = hex(0x0B0B0C); // tab strip, title bars and menu bar
    const ImVec4 border    = hex(0x000000); // black outlines, as in Forja
    const ImVec4 field     = hex(0x2A2A2D); // input fields
    const ImVec4 selection = hex(0x0E6FB5); // Forja blue, dark enough for white text
    const ImVec4 accent    = hex(0x1AA7FF); // Forja blue: active tab line, nav, drops
    const ImVec4 mint      = hex(0x7FF7C4); // Forja mint: checks, grabs, highlights

    colors[ImGuiCol_Text]                       = hex(0xF2F2F2);
    colors[ImGuiCol_TextDisabled]               = hex(0xA4A4AC);
    colors[ImGuiCol_WindowBg]                   = panel;
    colors[ImGuiCol_ChildBg]                    = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_PopupBg]                    = hex(0x232326);
    colors[ImGuiCol_Border]                     = border;
    colors[ImGuiCol_BorderShadow]               = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_FrameBg]                    = field;
    colors[ImGuiCol_FrameBgHovered]             = hex(0x333336);
    colors[ImGuiCol_FrameBgActive]              = hex(0x3D3D41);
    colors[ImGuiCol_TitleBg]                    = darkStrip;
    colors[ImGuiCol_TitleBgActive]              = darkStrip;
    colors[ImGuiCol_TitleBgCollapsed]           = darkStrip;
    colors[ImGuiCol_MenuBarBg]                  = darkStrip;
    colors[ImGuiCol_ScrollbarBg]                = hex(0x141416);
    colors[ImGuiCol_ScrollbarGrab]              = hex(0x4D4D52);
    colors[ImGuiCol_ScrollbarGrabHovered]       = hex(0x5E5E64);
    colors[ImGuiCol_ScrollbarGrabActive]        = accent;
    colors[ImGuiCol_CheckMark]                  = mint;
    colors[ImGuiCol_SliderGrab]                 = accent;
    colors[ImGuiCol_SliderGrabActive]           = mint;
    colors[ImGuiCol_Button]                     = hex(0x333336);
    colors[ImGuiCol_ButtonHovered]              = hex(0x1A7FC4);   // Forja: al pasar, azul
    colors[ImGuiCol_ButtonActive]               = hex(0x0E6FB5);
    colors[ImGuiCol_Header]                     = selection;
    colors[ImGuiCol_HeaderHovered]              = hex(0x2B3A47);
    colors[ImGuiCol_HeaderActive]               = hex(0x1585D4);
    colors[ImGuiCol_Separator]                  = border;
    colors[ImGuiCol_SeparatorHovered]           = hex(0x4A4A50);
    colors[ImGuiCol_SeparatorActive]            = mint;
    colors[ImGuiCol_ResizeGrip]                 = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_ResizeGripHovered]          = hex(0x5E5E64);
    colors[ImGuiCol_ResizeGripActive]           = mint;
    colors[ImGuiCol_InputTextCursor]            = mint;
    colors[ImGuiCol_Tab]                        = hex(0x16161A);
    colors[ImGuiCol_TabHovered]                 = hex(0x2C2C30);
    colors[ImGuiCol_TabSelected]                = panel;
    colors[ImGuiCol_TabSelectedOverline]        = mint;
    colors[ImGuiCol_TabDimmed]                  = hex(0x121214);
    colors[ImGuiCol_TabDimmedSelected]          = panel;
    colors[ImGuiCol_TabDimmedSelectedOverline]  = hex(0x3F8F6E);
    colors[ImGuiCol_DockingPreview]             = ImVec4(accent.x, accent.y, accent.z, 0.55f);
    colors[ImGuiCol_DockingEmptyBg]             = hex(0x000000);
    colors[ImGuiCol_PlotLines]                  = hex(0x9C9CA4);
    colors[ImGuiCol_PlotLinesHovered]           = hex(0xFF9F43);
    colors[ImGuiCol_PlotHistogram]              = accent;
    colors[ImGuiCol_PlotHistogramHovered]       = mint;
    colors[ImGuiCol_TableHeaderBg]              = hex(0x26262A);
    colors[ImGuiCol_TableBorderStrong]          = border;
    colors[ImGuiCol_TableBorderLight]           = hex(0x2A2A2D);
    colors[ImGuiCol_TableRowBg]                 = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_TableRowBgAlt]              = ImVec4(1.00f, 1.00f, 1.00f, 0.03f);
    colors[ImGuiCol_TextLink]                   = hex(0x4FC3FF);
    colors[ImGuiCol_TextSelectedBg]             = ImVec4(selection.x, selection.y, selection.z, 0.85f);
    colors[ImGuiCol_TreeLines]                  = hex(0x46464C);
    colors[ImGuiCol_DragDropTarget]             = mint;
    colors[ImGuiCol_DragDropTargetBg]           = ImVec4(mint.x, mint.y, mint.z, 0.12f);
    colors[ImGuiCol_UnsavedMarker]              = hex(0xFFD43B);
    colors[ImGuiCol_NavCursor]                  = accent;
    colors[ImGuiCol_NavWindowingHighlight]      = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
    colors[ImGuiCol_NavWindowingDimBg]          = ImVec4(0.00f, 0.00f, 0.00f, 0.45f);
    colors[ImGuiCol_ModalWindowDimBg]           = ImVec4(0.00f, 0.00f, 0.00f, 0.55f);
    colors[ImGuiCol_CheckboxSelectedBg]         = colors[ImGuiCol_FrameBg];

    Colors::Selection = selection;
    Colors::SelectionUnfocused = hex(0x3A3A40);
    Colors::FoldoutHeader = hex(0x2C2C2F);
    Colors::FoldoutHeaderHovered = hex(0x333336);
    Colors::FoldoutHeaderActive = hex(0x3D3D41);
    Colors::ToolbarBackground = hex(0x141416);
    Colors::ToolbarBorder = hex(0x000000);
    Colors::PrefabText = hex(0x4FC3FF);
    Colors::PrefabTextMuted = hex(0x4FC3FF, 0.75f);
    Colors::ErrorText = hex(0xFF5C5C);
    Colors::LogIcon = hex(0xC8C8D0);
    Colors::RowBackgroundAlt = hex(0x222225);
    Colors::PlayModeTint = ImVec4(0.80f, 0.86f, 0.92f, 1.00f);
    Colors::PhysicsAccent = hex(0xFF9F43);
    Colors::PhysicsAccentHovered = hex(0xFFB066);
    Colors::AnimationAudio = hex(0x3FBF7F);
    Colors::AnimationSnapshot = hex(0x9B6BE0);

    Colors::ButtonActivated = hex(0x0E6FB5);
    Colors::IconButtonHovered = ImVec4(1.0f, 1.0f, 1.0f, 0.10f);
    Colors::IconButtonActive = ImVec4(0.50f, 0.97f, 0.77f, 0.25f);
    Colors::FileCardBackground = hex(0x26262A);
    Colors::FileCardBackgroundHovered = hex(0x333336);
    Colors::SubtleText = hex(0xA4A4AC);
    Colors::filenameLabel = field;
    Colors::ExtEntityButton = hex(0x2F4A5E);
    Colors::ExtEntityButtonHovered = hex(0x3A5A72);
    Colors::ExtEntityButtonActive = hex(0x26404F);
    Colors::NestedHeader = hex(0x262629);
    Colors::NestedHeaderHovered = hex(0x303034);
    Colors::NestedHeaderActive = hex(0x3A3A3E);
    Colors::DisabledGreenText = ImLerp(colors[ImGuiCol_TextDisabled],
                                       ImVec4(0.38f, 0.72f, 0.46f, 1.00f),
                                       0.58f);
    Colors::ChildSceneText = ImVec4(0.55f, 0.80f, 0.85f, 1.0f); // Soft teal for child scenes
    Colors::SubSelectionText = ImVec4(1.00f, 0.60f, 0.00f, 1.00f);
    Colors::WarningText = hex(0xFFC83D);

    // main: a little roomier than Unity, as in Forja
    style.WindowPadding = ImVec2(8, 7);
    style.FramePadding = ImVec2(10, 6);   // Forja: botones y campos más grandes, como en Forja 2D
    style.ItemSpacing = ImVec2(8, 6);
    style.ItemInnerSpacing = ImVec2(4, 4);
    style.TouchExtraPadding = ImVec2(0, 0);
    style.IndentSpacing = 14;
    style.ScrollbarSize = 12;
    style.GrabMinSize = 12;

    // borders: black outlines on fields, buttons and floating windows (Forja)
    style.WindowBorderSize = 2;
    style.ChildBorderSize = 1;
    style.PopupBorderSize = 2;
    style.FrameBorderSize = 2;   // el borde negro grueso de Forja
    style.TabBorderSize = 0;
    style.TabBarBorderSize = 1;
    style.TabBarOverlineSize = 3;
    // Unity tabs carry no close cross; show it only under the mouse
    style.TabCloseButtonMinWidthSelected = 0;
    style.TabCloseButtonMinWidthUnselected = 0;

    // rounding
    style.WindowRounding = 14;
    style.ChildRounding = 8;
    style.FrameRounding = 10;
    style.PopupRounding = 14;
    style.ScrollbarRounding = 8;
    style.GrabRounding = 8;
    style.TabRounding = 10;

    // tables
    style.CellPadding = ImVec2(4, 2);
    style.TableAngledHeadersAngle = 0.61; //35 deg
    style.TableAngledHeadersTextAlign = ImVec2(0.50, 0.00);

    // widgets
    style.WindowTitleAlign = ImVec2(0.00, 0.50);
    style.WindowMenuButtonPosition = ImGuiDir::ImGuiDir_Right;
    style.ColorButtonPosition = ImGuiDir::ImGuiDir_Right;
    style.ButtonTextAlign = ImVec2(0.50, 0.50);
    style.SelectableTextAlign = ImVec2(0.00, 0.00);
    style.SeparatorTextBorderSize = 1;
    style.SeparatorTextAlign = ImVec2(0.00, 0.50);
    style.SeparatorTextPadding = ImVec2(12, 0);
    style.LogSliderDeadzone = 4;

    // docking: black gaps between panels
    style.DockingSeparatorSize = 3;

    g_baseStyle = style;
    for (size_t i = 0; i < kTintedCustomCount; i++) {
        g_baseCustomColors[i] = *kTintedCustomColors[i];
    }
    g_hasBaseStyle = true;
    g_appliedDpiScale = 0.0f;
    applyPlayModeTint(style);
}

void jasperengine::editor::Theme::applyDpiScale(float dpiScale) {
    if (!g_hasBaseStyle) {
        return;
    }
    if (dpiScale < 0.5f || dpiScale > 8.0f) {
        dpiScale = 1.0f;
    }
    if (g_appliedDpiScale == dpiScale) {
        return;
    }

    ImGuiStyle& style = ImGui::GetStyle();
    const float fontScaleDpi = style.FontScaleDpi;
    style = g_baseStyle;
    style.ScaleAllSizes(dpiScale * g_uiScale);
    // Fonts are rebuilt at the new size from here (dynamic font atlas)
    style.FontScaleMain = g_uiScale;
    applyPlayModeTint(style);
    // ConfigDpiScaleFonts overwrites FontScaleDpi per window; keep the current
    // value so this reset does not briefly unscale fonts.
    style.FontScaleDpi = fontScaleDpi;
    g_appliedDpiScale = dpiScale;
}

void jasperengine::editor::Theme::setUiScale(float uiScale) {
    g_uiScale = uiScale;
    // applyDpiScale() rescales the style on its next call
    g_appliedDpiScale = 0.0f;
}

float jasperengine::editor::Theme::uiScale() {
    return g_uiScale;
}

void jasperengine::editor::Theme::setPlayModeTint(bool active) {
    if (g_playModeTint == active || !g_hasBaseStyle) {
        return;
    }
    g_playModeTint = active;
    applyPlayModeTint(ImGui::GetStyle());
}

void jasperengine::editor::Theme::pushFoldoutHeaderColors() {
    ImGui::PushStyleColor(ImGuiCol_Header, Colors::FoldoutHeader);
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, Colors::FoldoutHeaderHovered);
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, Colors::FoldoutHeaderActive);
}

void jasperengine::editor::Theme::popFoldoutHeaderColors() {
    ImGui::PopStyleColor(3);
}

bool jasperengine::editor::Theme::foldoutHeader(const char* label, int flags) {
    pushFoldoutHeaderColors();
    const bool open = ImGui::CollapsingHeader(label, flags);
    popFoldoutHeaderColors();
    return open;
}

float jasperengine::editor::Theme::dpiScale() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (ctx && ctx->CurrentWindow && ctx->CurrentWindow->Viewport && ctx->CurrentWindow->Viewport->DpiScale > 0.0f) {
        return ctx->CurrentWindow->Viewport->DpiScale * g_uiScale;
    }
    return ((g_appliedDpiScale > 0.0f) ? g_appliedDpiScale : 1.0f) * g_uiScale;
}

float jasperengine::editor::Theme::dpi(float value) {
    return value * dpiScale();
}

ImVec2 jasperengine::editor::Theme::dpi(const ImVec2& value) {
    const float scale = dpiScale();
    return ImVec2(value.x * scale, value.y * scale);
}
