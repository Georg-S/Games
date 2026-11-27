#pragma once

#include <QMainWindow>
#include <QString>

#include <memory>
#include <optional>
#include <vector>

#include "ui_mainwindow.h"

#include "ChangePasswordDialog.hpp"
#include "CreateRoomDialog.hpp"
#include "LobbyModel.hpp"
#include "LoginDialog.hpp"
#include "NetworkClient.hpp"
#include "SettingsDialog.hpp"

class QAction;
class QLabel;
class QPushButton;
class QTableView;

/// Main lobby / server browser window.
class MainWindow : public QMainWindow
{
	Q_OBJECT
public:
	explicit MainWindow(QWidget* parent = nullptr);
	~MainWindow() override;

private:
	void setupLobbyUi();
	void submitAuthRequest(const Games::AuthRequestMsg& req);
	void openLoginDialog();
	void openCreateRoomDialog();
	void joinSelectedRoom();
	void spectateSelectedRoom();
	void leaveSelectedRoom();
	void updateUiState();
	void saveRememberedUsername(const QString& username, bool remember);
	const Games::RoomSummary* selectedRoom() const;

	std::unique_ptr<Ui::MainWindow> m_ui;
	std::unique_ptr<SettingsDialog> m_settingsDialog;
	std::unique_ptr<LoginDialog> m_loginDialog;
	std::unique_ptr<ChangePasswordDialog> m_changePasswordDialog;
	std::unique_ptr<CreateRoomDialog> m_createRoomDialog;
	std::unique_ptr<NetworkClient> m_networkClient;
	std::unique_ptr<LobbyModel> m_lobbyModel;

	QAction* m_actionConnect = nullptr;
	QAction* m_actionDisconnect = nullptr;
	QAction* m_actionChangePassword = nullptr;

	QLabel* m_connectionIconLabel = nullptr;
	QLabel* m_statusLabel = nullptr;
	QTableView* m_roomTable = nullptr;
	QPushButton* m_createButton = nullptr;
	QPushButton* m_joinButton = nullptr;
	QPushButton* m_spectateButton = nullptr;
	QPushButton* m_leaveButton = nullptr;
	QPushButton* m_refreshButton = nullptr;

	QString m_settingsFilePath;
	QString m_caCertFilePath;
	QString m_loggedInUser;
	std::optional<Games::AuthRequestMsg> m_pendingAuthRequest;
	std::vector<Games::CatalogEntry> m_catalog;
};
