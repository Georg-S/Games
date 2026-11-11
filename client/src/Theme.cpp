#include "Theme.hpp"

#include <QApplication>
#include <QFile>
#include <QPalette>
#include <QStyleFactory>
#include <QTextStream>

static QString loadStyleSheet(const QString& resourcePath)
{
	QFile file(resourcePath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
		return {};
	QTextStream stream(&file);
	return stream.readAll();
}

static QPalette darkPalette()
{
	QPalette palette;
	palette.setColor(QPalette::Window, QColor("#252526"));
	palette.setColor(QPalette::WindowText, QColor("#ffffff"));
	palette.setColor(QPalette::Base, QColor("#1e1e20"));
	palette.setColor(QPalette::AlternateBase, QColor("#2d2d30"));
	palette.setColor(QPalette::Text, QColor("#dcdcdc"));
	palette.setColor(QPalette::Highlight, QColor("#2a82da"));
	palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
	palette.setColor(QPalette::Button, QColor("#3c3c3f"));
	palette.setColor(QPalette::ButtonText, QColor("#dcdcdc"));
	palette.setColor(QPalette::PlaceholderText, QColor("#8c8c8c"));
	palette.setColor(QPalette::ToolTipBase, QColor("#2d2d30"));
	palette.setColor(QPalette::ToolTipText, QColor("#dcdcdc"));
	palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#8c8c8c"));
	palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#8c8c8c"));
	palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#8c8c8c"));
	return palette;
}

static QPalette lightPalette()
{
	QPalette palette;
	palette.setColor(QPalette::Window, QColor("#f0f0f0"));
	palette.setColor(QPalette::WindowText, QColor("#1e1e1e"));
	palette.setColor(QPalette::Base, QColor("#ffffff"));
	palette.setColor(QPalette::AlternateBase, QColor("#e6e6e6"));
	palette.setColor(QPalette::Text, QColor("#1e1e1e"));
	palette.setColor(QPalette::Highlight, QColor("#2a82da"));
	palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
	palette.setColor(QPalette::Button, QColor("#e6e6e6"));
	palette.setColor(QPalette::ButtonText, QColor("#1e1e1e"));
	palette.setColor(QPalette::PlaceholderText, QColor("#8c8c8c"));
	palette.setColor(QPalette::ToolTipBase, QColor("#ffffff"));
	palette.setColor(QPalette::ToolTipText, QColor("#1e1e1e"));
	palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#a0a0a0"));
	palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#a0a0a0"));
	palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#a0a0a0"));
	return palette;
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
	app->setPalette(theme == Theme::Dark ? darkPalette() : lightPalette());
	app->setStyleSheet(loadStyleSheet(":/app.qss"));
}