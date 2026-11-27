#pragma once
#include <QMainWindow>
#include <QMessageBox>

#include "ui_mainwindow.h"

#include "NetworkClient.hpp"
#include "SettingsDialog.hpp"

class MainWindow : public QMainWindow
{
	Q_OBJECT
public:
	explicit MainWindow(QWidget* parent = nullptr);

private:
	void connectUsingSettings();

	std::unique_ptr<Ui::MainWindow> m_ui;
	std::unique_ptr<SettingsDialog> m_settingsDialog;
	std::unique_ptr<NetworkClient> m_networkClient;
	QString m_settingsFilePath;
	QString m_caCertFilePath;
};
