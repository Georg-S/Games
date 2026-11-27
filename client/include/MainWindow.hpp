#pragma once
#include <QMainWindow>
#include <QMessageBox>
#include <QString>

#include <memory>
#include <optional>

#include "ui_mainwindow.h"

#include "ChangePasswordDialog.hpp"
#include "LoginDialog.hpp"
#include "NetworkClient.hpp"
#include "SettingsDialog.hpp"

class QAction;

class MainWindow : public QMainWindow
{
	Q_OBJECT
public:
	explicit MainWindow(QWidget* parent = nullptr);

private:
	void submitAuthRequest(const Games::AuthRequestMsg& req);
	void openLoginDialog();
	void updateAccountActions();
	void saveRememberedUsername(const QString& username, bool remember);

	std::unique_ptr<Ui::MainWindow> m_ui;
	std::unique_ptr<SettingsDialog> m_settingsDialog;
	std::unique_ptr<LoginDialog> m_loginDialog;
	std::unique_ptr<ChangePasswordDialog> m_changePasswordDialog;
	std::unique_ptr<NetworkClient> m_networkClient;

	QAction* m_actionConnect = nullptr;
	QAction* m_actionDisconnect = nullptr;
	QAction* m_actionChangePassword = nullptr;

	QString m_settingsFilePath;
	QString m_caCertFilePath;
	QString m_loggedInUser;
	std::optional<Games::AuthRequestMsg> m_pendingAuthRequest;
};
