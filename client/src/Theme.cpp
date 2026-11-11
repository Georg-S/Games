#include "Theme.hpp"

#include <QApplication>
#include <QFile>
#include <QStyleFactory>
#include <QTextStream>
#include <QWidget>

#ifdef _WIN32
#include <windows.h>
#include <dwmapi.h>
#endif

static QString loadStyleSheet(const QString& resourcePath)
{
	QFile file(resourcePath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
		return {};
	QTextStream stream(&file);
	return stream.readAll();
}

QString themeToString(Theme theme)
{
	switch (theme)
	{
	case Theme::Dark:
		return "Dark";
	case Theme::Light:
		return "Light";
	}
	return "Dark";
}

Theme stringToTheme(const QString& name)
{
	if (name == "Light")
		return Theme::Light;
	return Theme::Dark;
}

void applyTheme(Theme theme)
{
	QApplication* app = qobject_cast<QApplication*>(QApplication::instance());
	if (!app)
		return;

	app->setStyle(QStyleFactory::create("Fusion"));

	const QString resourcePath = theme == Theme::Dark ? ":/themes/dark.qss" : ":/themes/light.qss";
	app->setStyleSheet(loadStyleSheet(resourcePath));

	// The OS title bar (the "Games" bar at the very top of the window) is
	// drawn by Windows, not by Qt — so it can only be themed via DWM here.
	// Qt 6.8 has no QWindow::setTitleColor() API, hence the direct Win32 call.
#ifdef _WIN32
	// DWMWA_USE_IMMERSIVE_DARK_MODE = 20 (Windows 11). 0 = light, 1 = dark.
	const int darkMode = theme == Theme::Dark ? 1 : 0;
	for (QWidget* topLevel : QApplication::topLevelWidgets())
	{
		if (HWND hwnd = reinterpret_cast<HWND>(topLevel->winId()))
		{
			DwmSetWindowAttribute(hwnd, 20, &darkMode, sizeof(darkMode));
		}
	}
#endif
}
