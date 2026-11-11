#pragma once
#include <QDialog>

#include "ui_settingsdialog.h"

class SettingsDialog : public QDialog
{
	Q_OBJECT
public:
	explicit SettingsDialog(QWidget* parent = nullptr);

private:
	std::unique_ptr<Ui::SettingsDialog> m_ui;
};