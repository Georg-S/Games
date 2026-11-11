#pragma once
#include <QDialog>
#include <QString>

#include "ui_settingsdialog.h"

#include "Theme.hpp"

class SettingsDialog : public QDialog
{
	Q_OBJECT
public:
	explicit SettingsDialog(QWidget* parent = nullptr);

	QString getHost() const;
	int getPort() const;
	bool getConnectOnStart() const;
	Theme getTheme() const;

	void loadSettings(const QString& filePath);
	void saveSettings(const QString& filePath);

private:
	std::unique_ptr<Ui::SettingsDialog> m_ui;
};