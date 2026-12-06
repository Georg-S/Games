#pragma once

#include <QMainWindow>
#include <QString>

#include <map>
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
#include "StatisticsDialog.hpp"
#include "game/GameWindow.hpp"

class QAction;
class QCloseEvent;
class QLabel;
class QPushButton;
class QTableView;

/// Main lobby / server browser window.
class MainWindow : public QMainWindow
{
	Q_OBJECT
public:
	explicit MainWindow(bool autoConnectOnStart = true, QWidget* parent = nullptr);
	~MainWindow() override;

	/// Connects and signs in automatically (for scripted/dev testing).
	/// If `registerIfMissing` is true and login fails, retries once as a registration.
	void autoSignIn(const QString& username, const QString& password, bool registerIfMissing = true);

protected:
	void closeEvent(QCloseEvent* event) override;

private:
	void setupLobbyUi();
	void submitAuthRequest(const Games::AuthRequestMsg& req);
	void openLoginDialog();
	void openCreateRoomDialog();
	void openStatisticsDialog();
	void joinSelectedRoom();
	void spectateSelectedRoom();
	void leaveSelectedRoom();
	void updateUiState();
	void saveRememberedUsername(const QString& username, bool remember);
	const Games::RoomSummary* selectedRoom() const;
	int activeGameCount() const;
	void openOrFocusGameWindow(const Games::RoomInfoMsg& info);
	void closeAllGameWindows(bool deferDelete = true);

	std::unique_ptr<Ui::MainWindow> m_ui;
	std::unique_ptr<SettingsDialog> m_settingsDialog;
	std::unique_ptr<LoginDialog> m_loginDialog;
	std::unique_ptr<ChangePasswordDialog> m_changePasswordDialog;
	std::unique_ptr<CreateRoomDialog> m_createRoomDialog;
	std::unique_ptr<StatisticsDialog> m_statisticsDialog;
	std::unique_ptr<NetworkClient> m_networkClient;
	std::unique_ptr<LobbyModel> m_lobbyModel;
	std::map<uint32_t, std::unique_ptr<GameWindow>> m_gameWindows;

	QAction* m_actionConnect = nullptr;
	QAction* m_actionDisconnect = nullptr;
	QAction* m_actionChangePassword = nullptr;
	QAction* m_actionStatistics = nullptr;

	QLabel* m_connectionIconLabel = nullptr;
	QLabel* m_statusLabel = nullptr;
	QTableView* m_roomTable = nullptr;
	QPushButton* m_createButton = nullptr;
	QPushButton* m_joinButton = nullptr;
	QPushButton* m_spectateButton = nullptr;
	QPushButton* m_leaveButton = nullptr;
	QPushButton* m_refreshButton = nullptr;
	QPushButton* m_statsButton = nullptr;

	QString m_settingsFilePath;
	QString m_caCertFilePath;
	QString m_loggedInUser;
	std::optional<Games::AuthRequestMsg> m_pendingAuthRequest;
	std::optional<Games::AuthRequestMsg> m_autoRegisterFallback;
	std::vector<Games::CatalogEntry> m_catalog;
	bool m_isClosing = false;
};
