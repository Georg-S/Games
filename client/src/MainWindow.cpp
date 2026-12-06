#include "MainWindow.hpp"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDir>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

#include "Theme.hpp"

MainWindow::MainWindow(bool autoConnectOnStart, QWidget* parent)
	: QMainWindow(parent)
	, m_ui(std::make_unique<Ui::MainWindow>())
{
	m_ui->setupUi(this);
	resize(860, 520);

	QMenu* fileMenu = m_ui->menubar->addMenu(tr("&File"));
	fileMenu->addAction(m_ui->actionSettings);
	fileMenu->addSeparator();
	fileMenu->addAction(m_ui->actionQuit);

	QMenu* accountMenu = m_ui->menubar->addMenu(tr("&Account"));
	m_actionConnect = accountMenu->addAction(tr("&Connect"));
	m_actionDisconnect = accountMenu->addAction(tr("&Disconnect"));
	accountMenu->addSeparator();
	m_actionChangePassword = accountMenu->addAction(tr("Change &Password..."));
	m_actionStatistics = accountMenu->addAction(tr("&Statistics..."));

	QMenu* helpMenu = m_ui->menubar->addMenu(tr("&Help"));
	helpMenu->addAction(m_ui->actionAbout);

	connect(m_ui->actionSettings, &QAction::triggered, this, [this]()
	{
		if (m_settingsDialog->exec() == QDialog::Accepted)
		{
			m_settingsDialog->saveSettings(m_settingsFilePath);
			applyTheme(m_settingsDialog->getTheme());
		}
	});
	connect(m_ui->actionQuit, &QAction::triggered, this, &QWidget::close);
	connect(m_ui->actionAbout, &QAction::triggered, this, [this]()
	{
		QMessageBox::about(this, tr("About Games"), tr("Games client"));
	});

	m_settingsDialog = std::make_unique<SettingsDialog>(this);
	m_loginDialog = std::make_unique<LoginDialog>(this);
	m_changePasswordDialog = std::make_unique<ChangePasswordDialog>(this);
	m_createRoomDialog = std::make_unique<CreateRoomDialog>(this);
	m_statisticsDialog = std::make_unique<StatisticsDialog>(this);
	m_networkClient = std::make_unique<NetworkClient>(this);
	m_lobbyModel = std::make_unique<LobbyModel>(this);

	setupLobbyUi();

	connect(m_actionConnect, &QAction::triggered, this, &MainWindow::openLoginDialog);
	connect(m_actionDisconnect, &QAction::triggered, this, [this]()
	{
		m_pendingAuthRequest.reset();
		m_networkClient->disconnectFromServer();
	});
	connect(m_actionChangePassword, &QAction::triggered, this, [this]()
	{
		m_changePasswordDialog->clearFields();
		m_changePasswordDialog->adjustSize();
		m_changePasswordDialog->open();
	});
	connect(m_actionStatistics, &QAction::triggered, this, &MainWindow::openStatisticsDialog);
	connect(m_statisticsDialog.get(), &StatisticsDialog::refreshRequested, this, [this](const QString& filter)
	{
		m_networkClient->requestStats(filter.toStdString());
	});

	connect(m_loginDialog.get(), &LoginDialog::loginRequested, this, [this](const QString& user, const QString& pass)
	{
		Games::AuthRequestMsg req;
		req.protocolVersion = Games::kProtocolVersion;
		req.isRegister = false;
		req.username = user.toStdString();
		req.password = pass.toStdString();
		submitAuthRequest(req);
	});
	connect(m_loginDialog.get(), &LoginDialog::registerRequested, this, [this](const QString& user, const QString& pass)
	{
		Games::AuthRequestMsg req;
		req.protocolVersion = Games::kProtocolVersion;
		req.isRegister = true;
		req.username = user.toStdString();
		req.password = pass.toStdString();
		submitAuthRequest(req);
	});
	connect(m_loginDialog.get(), &QDialog::rejected, this, [this]()
	{
		m_pendingAuthRequest.reset();
		if (m_loggedInUser.isEmpty() && m_networkClient->isConnected())
			m_networkClient->disconnectFromServer();
	});

	connect(m_changePasswordDialog.get(), &ChangePasswordDialog::changePasswordRequested, this,
		[this](const QString& currentPass, const QString& newPass)
	{
		m_networkClient->changePassword(currentPass.toStdString(), newPass.toStdString());
	});

	connect(m_networkClient.get(), &NetworkClient::connected, this, [this]()
	{
		updateUiState();
		if (m_pendingAuthRequest.has_value())
		{
			const auto req = std::move(*m_pendingAuthRequest);
			m_pendingAuthRequest.reset();
			m_networkClient->sendAuthRequest(req);
		}
	});
	connect(m_networkClient.get(), &NetworkClient::disconnected, this, [this]()
	{
		const bool wasLoggedIn = !m_loggedInUser.isEmpty();
		m_loggedInUser.clear();
		m_pendingAuthRequest.reset();
		closeAllGameWindows();
		m_lobbyModel->clear();

		if (m_changePasswordDialog->isVisible())
			m_changePasswordDialog->reject();
		if (m_statisticsDialog->isVisible())
			m_statisticsDialog->close();

		if (m_loginDialog->isVisible())
			m_loginDialog->setBusy(false);

		if (wasLoggedIn)
			m_statusLabel->setText(tr("Disconnected from server."));
		updateUiState();
	});
	connect(m_networkClient.get(), &NetworkClient::connectionFailed, this, [this]()
	{
		m_loggedInUser.clear();
		m_pendingAuthRequest.reset();
		const QString err = tr("Unable to connect to %1:%2.")
			.arg(m_settingsDialog->getHost())
			.arg(m_settingsDialog->getPort());
		m_statusLabel->setText(err);
		if (m_loginDialog->isVisible())
		{
			m_loginDialog->setBusy(false);
			m_loginDialog->showError(err);
		}
		updateUiState();
	});
	connect(m_networkClient.get(), &NetworkClient::errorOccurred, this, [this](const QString& err)
	{
		m_pendingAuthRequest.reset();
		const QString msg = tr("Connection error: %1").arg(err);
		m_statusLabel->setText(msg);
		if (m_loginDialog->isVisible())
		{
			m_loginDialog->setBusy(false);
			m_loginDialog->showError(msg);
		}
		updateUiState();
	});

	connect(m_networkClient.get(), &NetworkClient::authResultReceived, this, [this](const Games::AuthResultMsg& msg)
	{
		m_pendingAuthRequest.reset();
		m_loginDialog->setBusy(false);
		if (!msg.success)
		{
			if (m_autoRegisterFallback.has_value())
			{
				const auto regReq = std::move(*m_autoRegisterFallback);
				m_autoRegisterFallback.reset();
				m_statusLabel->setText(tr("Account not found — registering %1...")
					.arg(QString::fromUtf8(regReq.username.c_str())));
				// Wait past the server's 1s failed-auth cooldown before retrying as registration
				QTimer::singleShot(1100, this, [this, regReq]()
				{
					submitAuthRequest(regReq);
				});

				return;
			}

			const QString err = QString::fromUtf8(msg.errorMessage.c_str());
			if (m_loginDialog->isVisible())
				m_loginDialog->showError(err);
			else
				m_statusLabel->setText(tr("Sign-in failed: %1").arg(err));

			return;
		}

		m_autoRegisterFallback.reset();
		m_loggedInUser = QString::fromUtf8(msg.username.c_str());
		if (m_loginDialog->isVisible())
		{
			saveRememberedUsername(m_loggedInUser, m_loginDialog->rememberUsername());
			m_loginDialog->clearPasswords();
			m_loginDialog->accept();
		}
		m_statusLabel->setText(tr("Signed in as %1 (%2:%3)")
			.arg(m_loggedInUser)
			.arg(m_settingsDialog->getHost())
			.arg(m_settingsDialog->getPort()));
		updateUiState();
	});

	connect(m_networkClient.get(), &NetworkClient::kicked, this, [this](const Games::KickedMsg& msg)
	{
		QMessageBox::warning(this, tr("Disconnected"), QString::fromUtf8(msg.reason.c_str()));
	});

	connect(m_networkClient.get(), &NetworkClient::changePasswordResultReceived, this,
		[this](const Games::ChangePasswordResultMsg& msg)
		{
			m_changePasswordDialog->setBusy(false);
			if (!msg.success)
			{
				m_changePasswordDialog->showError(QString::fromUtf8(msg.errorMessage.c_str()));

				return;
			}

			m_changePasswordDialog->clearFields();
			m_changePasswordDialog->accept();
			QMessageBox::information(this, tr("Password Changed"), tr("Your password has been updated."));
		});

	connect(m_networkClient.get(), &NetworkClient::catalogReceived, this, [this](const Games::CatalogMsg& msg)
	{
		m_catalog = msg.entries;
		m_lobbyModel->setCatalog(m_catalog);
		m_createRoomDialog->setCatalog(m_catalog);
		m_statisticsDialog->setCatalog(m_catalog);
		updateUiState();
	});

	connect(m_networkClient.get(), &NetworkClient::roomListReceived, this, [this](const Games::RoomListMsg& msg)
	{
		m_lobbyModel->setRooms(msg.rooms);
		updateUiState();
	});

	connect(m_networkClient.get(), &NetworkClient::roomUpdated, this, [this](const Games::RoomSummary& summary)
	{
		m_lobbyModel->upsertRoom(summary);
		if (auto it = m_gameWindows.find(summary.roomId); it != m_gameWindows.end())
			it->second->updateRoomSummary(summary);
		updateUiState();
	});

	connect(m_networkClient.get(), &NetworkClient::roomRemoved, this, [this](const Games::RoomRemovedMsg& msg)
	{
		m_lobbyModel->removeRoom(msg.roomId);
		if (auto it = m_gameWindows.find(msg.roomId); it != m_gameWindows.end())
		{
			auto win = std::move(it->second);
			m_gameWindows.erase(it);
			if (win)
			{
				win->disconnect(this);
				win->forceCloseWithoutPrompt();
				win.release()->deleteLater();
			}
		}
		updateUiState();
	});

	connect(m_networkClient.get(), &NetworkClient::roomInfoReceived, this, [this](const Games::RoomInfoMsg& msg)
	{
		m_lobbyModel->upsertRoom(msg.summary);
		openOrFocusGameWindow(msg);
		updateUiState();
	});

	connect(m_networkClient.get(), &NetworkClient::roomErrorReceived, this, [this](const Games::RoomErrorMsg& msg)
	{
		const QString text = QString::fromUtf8(msg.errorMessage.c_str());
		if (msg.roomId != 0)
		{
			if (auto it = m_gameWindows.find(msg.roomId); it != m_gameWindows.end())
			{
				it->second->showActionRejected(text);

				return;
			}
		}

		QMessageBox::warning(this, tr("Lobby Error"), text);
	});

	connect(m_networkClient.get(), &NetworkClient::gameViewReceived, this, [this](const Games::GameViewMsg& msg)
	{
		if (auto it = m_gameWindows.find(msg.roomId); it != m_gameWindows.end())
			it->second->applyGameView(msg);
	});

	connect(m_networkClient.get(), &NetworkClient::gameOverReceived, this, [this](const Games::GameOverMsg& msg)
	{
		if (auto it = m_gameWindows.find(msg.roomId); it != m_gameWindows.end())
			it->second->applyGameOver(msg);
	});

	connect(m_networkClient.get(), &NetworkClient::clockUpdated, this, [this](const Games::ClockUpdateMsg& msg)
	{
		if (auto it = m_gameWindows.find(msg.roomId); it != m_gameWindows.end())
			it->second->applyClockUpdate(msg);
	});

	connect(m_networkClient.get(), &NetworkClient::actionRejected, this, [this](const Games::ActionRejectedMsg& msg)
	{
		if (auto it = m_gameWindows.find(msg.roomId); it != m_gameWindows.end())
			it->second->showActionRejected(QString::fromUtf8(msg.reason.c_str()));
	});

	connect(m_networkClient.get(), &NetworkClient::requestStateReceived, this, [this](const Games::RequestStateMsg& msg)
	{
		if (auto it = m_gameWindows.find(msg.roomId); it != m_gameWindows.end())
			it->second->applyRequestState(msg);
	});

	connect(m_networkClient.get(), &NetworkClient::statsReceived, this, [this](const Games::StatsMsg& msg)
	{
		m_statisticsDialog->applyStats(msg);
	});

	const QDir appDir(QCoreApplication::applicationDirPath());
	m_settingsFilePath = appDir.filePath("GamesClient.ini");
	m_caCertFilePath = appDir.filePath("config/ca.crt");
	m_settingsDialog->loadSettings(m_settingsFilePath);
	applyTheme(m_settingsDialog->getTheme());
	updateUiState();

	if (autoConnectOnStart && m_settingsDialog->getConnectOnStart())
		openLoginDialog();
}

void MainWindow::autoSignIn(const QString& username, const QString& password, bool registerIfMissing)
{
	Games::AuthRequestMsg loginReq;
	loginReq.protocolVersion = Games::kProtocolVersion;
	loginReq.isRegister = false;
	loginReq.username = username.toStdString();
	loginReq.password = password.toStdString();

	if (registerIfMissing)
	{
		Games::AuthRequestMsg regReq = loginReq;
		regReq.isRegister = true;
		m_autoRegisterFallback = regReq;
	}
	else
	{
		m_autoRegisterFallback.reset();
	}

	submitAuthRequest(loginReq);
}

MainWindow::~MainWindow()
{
	m_isClosing = true;
	if (m_roomTable)
	{
		if (auto* selModel = m_roomTable->selectionModel())
			selModel->disconnect(this);
		m_roomTable->setModel(nullptr);
	}
	closeAllGameWindows(false);
	if (m_networkClient)
	{
		m_networkClient->disconnect(this);
		m_networkClient->disconnectFromServer(false);
	}
}

void MainWindow::closeEvent(QCloseEvent* event)
{
	const int runningGames = activeGameCount();
	if (runningGames > 0)
	{
		const QString prompt = (runningGames == 1)
			? tr("A game is currently running. Are you sure you want to close the client?")
			: tr("%1 games are currently running. Are you sure you want to close the client?").arg(runningGames);
		const auto reply = QMessageBox::question(
			this,
			tr("Close Client"),
			prompt,
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No);
		if (reply != QMessageBox::Yes)
		{
			event->ignore();

			return;
		}
	}

	m_isClosing = true;
	m_pendingAuthRequest.reset();
	m_autoRegisterFallback.reset();

	if (m_networkClient)
	{
		m_networkClient->disconnect(this);
		m_networkClient->disconnectFromServer(false);
	}

	closeAllGameWindows(true);

	if (m_statisticsDialog && m_statisticsDialog->isVisible())
		m_statisticsDialog->close();
	if (m_loginDialog && m_loginDialog->isVisible())
		m_loginDialog->reject();
	if (m_changePasswordDialog && m_changePasswordDialog->isVisible())
		m_changePasswordDialog->reject();
	if (m_createRoomDialog && m_createRoomDialog->isVisible())
		m_createRoomDialog->reject();

	event->accept();
}

void MainWindow::setupLobbyUi()
{
	auto* rootLayout = qobject_cast<QVBoxLayout*>(m_ui->centralwidget->layout());
	if (!rootLayout)
		rootLayout = new QVBoxLayout(m_ui->centralwidget);

	auto* topBar = new QHBoxLayout();
	m_connectionIconLabel = new QLabel(this);
	m_connectionIconLabel->setFixedSize(16, 16);
	m_connectionIconLabel->setAlignment(Qt::AlignCenter);
	m_statusLabel = new QLabel(tr("Not connected."), this);
	topBar->addWidget(m_connectionIconLabel);
	topBar->addWidget(m_statusLabel, 1);

	m_createButton = new QPushButton(tr("Create Game"), this);
	m_joinButton = new QPushButton(tr("Join"), this);
	m_spectateButton = new QPushButton(tr("Spectate"), this);
	m_leaveButton = new QPushButton(tr("Leave"), this);
	m_refreshButton = new QPushButton(tr("Refresh"), this);
	m_statsButton = new QPushButton(tr("Statistics"), this);

	topBar->addWidget(m_createButton);
	topBar->addWidget(m_joinButton);
	topBar->addWidget(m_spectateButton);
	topBar->addWidget(m_leaveButton);
	topBar->addWidget(m_refreshButton);
	topBar->addWidget(m_statsButton);
	rootLayout->addLayout(topBar);

	m_roomTable = new QTableView(this);
	m_roomTable->setModel(m_lobbyModel.get());
	m_roomTable->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_roomTable->setSelectionMode(QAbstractItemView::SingleSelection);
	m_roomTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_roomTable->setAlternatingRowColors(true);
	m_roomTable->verticalHeader()->hide();
	m_roomTable->horizontalHeader()->setStretchLastSection(true);
	m_roomTable->horizontalHeader()->setSectionResizeMode(LobbyModel::ColPlayers, QHeaderView::Stretch);
	rootLayout->addWidget(m_roomTable, 1);

	connect(m_createButton, &QPushButton::clicked, this, &MainWindow::openCreateRoomDialog);
	connect(m_joinButton, &QPushButton::clicked, this, &MainWindow::joinSelectedRoom);
	connect(m_spectateButton, &QPushButton::clicked, this, &MainWindow::spectateSelectedRoom);
	connect(m_leaveButton, &QPushButton::clicked, this, &MainWindow::leaveSelectedRoom);
	connect(m_refreshButton, &QPushButton::clicked, this, [this]()
	{
		m_networkClient->requestRoomList();
	});
	connect(m_statsButton, &QPushButton::clicked, this, &MainWindow::openStatisticsDialog);
	connect(m_roomTable->selectionModel(), &QItemSelectionModel::selectionChanged, this,
		[this](const QItemSelection&, const QItemSelection&) { updateUiState(); });
	connect(m_roomTable, &QTableView::doubleClicked, this, [this](const QModelIndex&)
	{
		if (const auto* room = selectedRoom())
		{
			if (room->status == Games::RoomStatus::Waiting)
				joinSelectedRoom();
			else
				spectateSelectedRoom();
		}
	});
}

void MainWindow::submitAuthRequest(const Games::AuthRequestMsg& req)
{
	if (m_networkClient->isConnected())
	{
		m_networkClient->sendAuthRequest(req);

		return;
	}

	m_pendingAuthRequest = req;
	m_statusLabel->setText(tr("Connecting to %1:%2...")
		.arg(m_settingsDialog->getHost())
		.arg(m_settingsDialog->getPort()));

	if (!m_networkClient->connectToServer(
		m_settingsDialog->getHost(),
		static_cast<uint16_t>(m_settingsDialog->getPort()),
		m_caCertFilePath))
	{
		m_pendingAuthRequest.reset();
	}
	updateUiState();
}

void MainWindow::openLoginDialog()
{
	QSettings settings(m_settingsFilePath, QSettings::IniFormat);
	const bool remember = settings.value("account/rememberUsername", true).toBool();
	const QString rememberedUser = settings.value("account/username", QString()).toString();

	m_loginDialog->clearPasswords();
	m_loginDialog->showError(QString());
	m_loginDialog->setBusy(false);
	m_loginDialog->setRememberedUsername(rememberedUser, remember);
	m_loginDialog->adjustSize();
	m_loginDialog->open();
}

void MainWindow::openCreateRoomDialog()
{
	if (m_catalog.empty())
	{
		m_networkClient->requestCatalog();

		return;
	}

	m_createRoomDialog->adjustSize();
	if (m_createRoomDialog->exec() == QDialog::Accepted)
		m_networkClient->createRoom(m_createRoomDialog->buildRequest());
}

void MainWindow::openStatisticsDialog()
{
	m_networkClient->requestStats(m_statisticsDialog->currentOpponentFilter().toStdString());
	m_statisticsDialog->show();
	m_statisticsDialog->raise();
	m_statisticsDialog->activateWindow();
}

void MainWindow::joinSelectedRoom()
{
	if (const auto* room = selectedRoom())
		m_networkClient->joinRoom(room->roomId);
}

void MainWindow::spectateSelectedRoom()
{
	if (const auto* room = selectedRoom())
		m_networkClient->spectateRoom(room->roomId);
}

void MainWindow::leaveSelectedRoom()
{
	if (const auto* room = selectedRoom())
		m_networkClient->leaveRoom(room->roomId);
}

const Games::RoomSummary* MainWindow::selectedRoom() const
{
	if (!m_roomTable || !m_roomTable->selectionModel())
		return nullptr;

	const auto rows = m_roomTable->selectionModel()->selectedRows();
	if (rows.isEmpty())
		return nullptr;

	return m_lobbyModel->roomAt(rows.first().row());
}

void MainWindow::updateUiState()
{
	if (m_isClosing)
		return;

	const bool connected = m_networkClient->isConnected();
	const bool loggedIn = connected && !m_loggedInUser.isEmpty();

	if (m_connectionIconLabel)
	{
		const QIcon icon(connected ? ":/icons/status-connected.svg" : ":/icons/status-disconnected.svg");
		m_connectionIconLabel->setPixmap(icon.pixmap(16, 16));
		if (loggedIn)
		{
			m_connectionIconLabel->setToolTip(tr("Connected to %1:%2 as %3")
				.arg(m_settingsDialog->getHost())
				.arg(m_settingsDialog->getPort())
				.arg(m_loggedInUser));
		}
		else if (connected)
		{
			m_connectionIconLabel->setToolTip(tr("Connected to %1:%2 (not signed in)")
				.arg(m_settingsDialog->getHost())
				.arg(m_settingsDialog->getPort()));
		}
		else
		{
			m_connectionIconLabel->setToolTip(tr("Disconnected"));
		}
	}

	m_actionConnect->setEnabled(!connected);
	m_actionDisconnect->setEnabled(connected);
	m_actionChangePassword->setEnabled(loggedIn);
	m_actionStatistics->setEnabled(loggedIn);

	m_createButton->setEnabled(loggedIn && !m_catalog.empty());
	m_refreshButton->setEnabled(loggedIn);
	m_statsButton->setEnabled(loggedIn);

	const auto* room = selectedRoom();
	const bool hasSelection = loggedIn && (room != nullptr);
	m_joinButton->setEnabled(hasSelection && room->status == Games::RoomStatus::Waiting);
	m_spectateButton->setEnabled(hasSelection);
	m_leaveButton->setEnabled(hasSelection);
}

void MainWindow::saveRememberedUsername(const QString& username, bool remember)
{
	QSettings settings(m_settingsFilePath, QSettings::IniFormat);
	settings.setValue("account/rememberUsername", remember);
	settings.setValue("account/username", remember ? username : QString());
}

int MainWindow::activeGameCount() const
{
	int count = 0;
	for (const auto& [id, win] : m_gameWindows)
	{
		if (win && win->isActiveGame())
			++count;
	}

	return count;
}

void MainWindow::openOrFocusGameWindow(const Games::RoomInfoMsg& info)
{
	const uint32_t roomId = info.summary.roomId;
	if (auto it = m_gameWindows.find(roomId); it != m_gameWindows.end())
	{
		it->second->applyRoomInfo(info);
		it->second->show();
		it->second->raise();
		it->second->activateWindow();

		return;
	}

	const auto* catalogEntry = Games::findCatalogEntry(m_catalog, info.summary.gameType, info.summary.mode);
	auto win = std::make_unique<GameWindow>(info, catalogEntry, m_loggedInUser);

	connect(win.get(), &GameWindow::actionSubmitted, this, [this](uint32_t id, const std::vector<uint8_t>& data)
	{
		m_networkClient->submitAction(id, data);
	});
	connect(win.get(), &GameWindow::resignRequested, this, [this](uint32_t id)
	{
		m_networkClient->resign(id);
	});
	connect(win.get(), &GameWindow::offerDrawRequested, this, [this](uint32_t id)
	{
		m_networkClient->offerDraw(id);
	});
	connect(win.get(), &GameWindow::takebackRequested, this, [this](uint32_t id)
	{
		m_networkClient->requestTakeback(id);
	});
	connect(win.get(), &GameWindow::rematchRequested, this, [this](uint32_t id)
	{
		m_networkClient->offerRematch(id);
	});
	connect(win.get(), &GameWindow::respondToRequest, this, [this](uint32_t id, Games::RequestKind kind, bool accept)
	{
		m_networkClient->respondToRequest(id, kind, accept);
	});
	connect(win.get(), &GameWindow::perspectiveChanged, this, [this](uint32_t id, int8_t seatIndex)
	{
		m_networkClient->setPerspective(id, seatIndex);
	});
	connect(win.get(), &GameWindow::leaveRequested, this, [this](uint32_t id)
	{
		m_networkClient->leaveRoom(id);
		if (auto it = m_gameWindows.find(id); it != m_gameWindows.end())
		{
			it->second.release()->deleteLater();
			m_gameWindows.erase(it);
		}
	});

	win->show();
	m_gameWindows.emplace(roomId, std::move(win));
}

void MainWindow::closeAllGameWindows(bool deferDelete)
{
	auto windows = std::move(m_gameWindows);
	m_gameWindows.clear();

	for (auto& [id, win] : windows)
	{
		if (!win)
			continue;

		win->disconnect(this);
		win->forceCloseWithoutPrompt();
		if (deferDelete)
			win.release()->deleteLater();
	}
}
