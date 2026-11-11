#pragma once
#include <QString>

enum class Theme
{
	Dark,
	Light,
};

QString themeToString(Theme theme);
Theme stringToTheme(const QString& name);

// Applies the given theme to the whole application (Fusion style + QSS).
void applyTheme(Theme theme);
