// Inside the program a path always has '/'. Only here it gets the form a user sees.
#pragma once

#include <QString>

namespace paths {

enum class Platform { Unix, Windows };
#ifdef Q_OS_WIN
inline constexpr Platform here = Platform::Windows;
#else
inline constexpr Platform here = Platform::Unix;
#endif

// As the user sees it: `~` for the home folder and, on Windows, `\`.
QString shown(const QString& path, const QString& home, Platform platform = here);
QString shown(const QString& path);
// The last part.
QString name(const QString& path);

}  // namespace paths
