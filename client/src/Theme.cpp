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
	palette.setColor(QPalette::WindowText, QColor("#e6e6e6"));
	palette.setColor(QPalette::Base, QColor("#1e1e20"));
	palette.setColor(QPalette::AlternateBase, QColor("#2d2d30"));
	palette.setColor(QPalette::Text, QColor("#e6e6e6"));
	palette.setColor(QPalette::Highlight, QColor("#2a82da"));
	palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
	palette.setColor(QPalette::Button, QColor("#3a3a3d"));
	palette.setColor(QPalette::ButtonText, QColor("#e6e6e6"));
	palette.setColor(QPalette::Light, QColor("#4a4a4e"));
	palette.setColor(QPalette::Midlight, QColor("#3e3e42"));
	palette.setColor(QPalette::Mid, QColor("#323235"));
	palette.setColor(QPalette::Dark, QColor("#1b1b1d"));
	palette.setColor(QPalette::Shadow, QColor("#111112"));
	palette.setColor(QPalette::PlaceholderText, QColor("#8c8c8c"));
	palette.setColor(QPalette::ToolTipBase, QColor("#2d2d30"));
	palette.setColor(QPalette::ToolTipText, QColor("#e6e6e6"));
	palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#808080"));
	palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#808080"));
	palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#808080"));

	return palette;
}

static QPalette lightPalette()
{
	QPalette palette;
	palette.setColor(QPalette::Window, QColor("#f3f3f3"));
	palette.setColor(QPalette::WindowText, QColor("#1e1e1e"));
	palette.setColor(QPalette::Base, QColor("#ffffff"));
	palette.setColor(QPalette::AlternateBase, QColor("#eaeaea"));
	palette.setColor(QPalette::Text, QColor("#1e1e1e"));
	palette.setColor(QPalette::Highlight, QColor("#2a82da"));
	palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
	palette.setColor(QPalette::Button, QColor("#e6e6e6"));
	palette.setColor(QPalette::ButtonText, QColor("#1e1e1e"));
	palette.setColor(QPalette::Light, QColor("#ffffff"));
	palette.setColor(QPalette::Midlight, QColor("#f0f0f0"));
	palette.setColor(QPalette::Mid, QColor("#d0d0d0"));
	palette.setColor(QPalette::Dark, QColor("#b0b0b0"));
	palette.setColor(QPalette::Shadow, QColor("#8c8c8c"));
	palette.setColor(QPalette::PlaceholderText, QColor("#8c8c8c"));
	palette.setColor(QPalette::ToolTipBase, QColor("#ffffff"));
	palette.setColor(QPalette::ToolTipText, QColor("#1e1e1e"));
	palette.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#9a9a9a"));
	palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#9a9a9a"));
	palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#9a9a9a"));

	return palette;
}

static QString resolveThemeStyleSheet(Theme theme)
{
	QString qss = loadStyleSheet(":/app.qss");
	if (theme == Theme::Dark)
	{
		qss.replace("{{BG_WINDOW}}", "#252526");
		qss.replace("{{BG_SURFACE}}", "#2d2d30");
		qss.replace("{{BG_INPUT}}", "#1e1e20");
		qss.replace("{{BG_CONTROL}}", "#3a3a3d");
		qss.replace("{{BG_HOVER}}", "#46464a");
		qss.replace("{{BG_PRESSED}}", "#323236");
		qss.replace("{{BORDER}}", "#454549");
		qss.replace("{{BORDER_HOVER}}", "#5e5e64");
		qss.replace("{{ACCENT}}", "#2a82da");
		qss.replace("{{ACCENT_HOVER}}", "#3592ec");
		qss.replace("{{TEXT}}", "#e6e6e6");
		qss.replace("{{TEXT_MUTED}}", "#8c8c8c");
		qss.replace("{{TEXT_DISABLED}}", "#68686d");
		qss.replace("{{ARROW_ICON}}", ":/icons/arrow-down-dark.svg");
		qss.replace("{{CHECK_ICON}}", ":/icons/check-dark.svg");
	}
	else
	{
		qss.replace("{{BG_WINDOW}}", "#f3f3f3");
		qss.replace("{{BG_SURFACE}}", "#ffffff");
		qss.replace("{{BG_INPUT}}", "#ffffff");
		qss.replace("{{BG_CONTROL}}", "#e6e6e6");
		qss.replace("{{BG_HOVER}}", "#dadada");
		qss.replace("{{BG_PRESSED}}", "#cccccc");
		qss.replace("{{BORDER}}", "#c8c8c8");
		qss.replace("{{BORDER_HOVER}}", "#a0a0a0");
		qss.replace("{{ACCENT}}", "#2a82da");
		qss.replace("{{ACCENT_HOVER}}", "#3592ec");
		qss.replace("{{TEXT}}", "#1e1e1e");
		qss.replace("{{TEXT_MUTED}}", "#7a7a7a");
		qss.replace("{{TEXT_DISABLED}}", "#a0a0a0");
		qss.replace("{{ARROW_ICON}}", ":/icons/arrow-down-light.svg");
		qss.replace("{{CHECK_ICON}}", ":/icons/check-dark.svg");
	}

	return qss;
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
	app->setStyleSheet(resolveThemeStyleSheet(theme));
}
