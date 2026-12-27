#pragma once

#include <QColor>
#include <QString>

class QApplication;

namespace StudioTheme {

// Refined Unreal / DaVinci / Photoshop obsidian studio palette.
inline constexpr const char *kBgDeep      = "#0b0d12";
inline constexpr const char *kBgWindow    = "#11141c";
inline constexpr const char *kBgPanel     = "#161a24";
inline constexpr const char *kBgElevated  = "#1c212e";
inline constexpr const char *kBgInput     = "#0f1219";
inline constexpr const char *kBgHover     = "#232938";
inline constexpr const char *kBorder      = "#252b3b";
inline constexpr const char *kBorderLight = "#323b50";

inline constexpr const char *kTextPrimary = "#e6eaf2";
inline constexpr const char *kTextSecond  = "#9aa5ba";
inline constexpr const char *kTextMuted   = "#667188";

inline constexpr const char *kAccentCyan  = "#00e5ff";
inline constexpr const char *kAccentViolet= "#8b5cf6";
inline constexpr const char *kAccentPink  = "#ff2a85";
inline constexpr const char *kAccentGreen = "#22d391";
inline constexpr const char *kAccentAmber = "#f59e0b";
inline constexpr const char *kAccentRed   = "#f43f5e";

QString globalStyleSheet();
QString adsDockStyleSheet();
void apply(QApplication &app);

} // namespace StudioTheme
