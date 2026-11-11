#pragma once
#include <QMainWindow>
#include <QMessageBox>

#include "ui_mainwindow.h"

#include "SettingsDialog.hpp"

class MainWindow : public QMainWindow
{
	Q_OBJECT
public:
	explicit MainWindow(QWidget* parent = nullptr);

private slots:
	void on_actionSettings_triggered();
	void on_actionQuit_triggered();
	void on_actionAbout_triggered();

private:
	std::unique_ptr<Ui::MainWindow> m_ui;
	std::unique_ptr<SettingsDialog> m_settingsDialog;
};
