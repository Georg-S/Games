#include "game/GameWindow.hpp"

#include <QCloseEvent>
#include <QMessageBox>
#include <QPointer>
#include <QStringList>

#include "GameCore/IGame.hpp"
#include "GameCore/Result.hpp"
#include "games/GameView.hpp"
#include "games/GameViewFactory.hpp"

GameWindow::GameWindow(
	const Games::RoomInfoMsg& roomInfo,
	const Games::CatalogEntry* catalogEntry,
	const QString& localUsername,
	QWidget* parent)
	: QWidget(parent, Qt::Window)
	, m_ui(std::make_unique<Ui::GameWindow>())
	, m_summary(roomInfo.summary)
	, m_localUsername(localUsername)
	, m_assignedSeat(roomInfo.assignedSeat)
	, m_isSpectator(roomInfo.isSpectator)
{
	if (catalogEntry)
		m_catalogEntry = *catalogEntry;

	m_ui->setupUi(this);
	setAttribute(Qt::WA_DeleteOnClose, false);
	updateWindowTitle();

	m_ui->resultBanner->hide();
	m_ui->requestBar->hide();
	m_ui->feedbackLabel->hide();
	m_ui->perspectiveContainer->setVisible(m_isSpectator);
	m_ui->rematchButton->hide();
	m_ui->clockContainer->setVisible(m_summary.timeControl.initialSeconds > 0);
	if (m_summary.timeControl.initialSeconds > 0)
	{
		m_clockBaseMs.assign(m_summary.maxSeats, m_summary.timeControl.initialSeconds * 1000u);
		m_clockActiveSeat = -1;
	}

	m_clockTimer.setInterval(100);
	connect(&m_clockTimer, &QTimer::timeout, this, &GameWindow::refreshClockDisplay);

	// Insert the game-specific board view into boardContainer
	m_gameView = createGameView(m_summary.gameType, m_ui->boardContainer);
	m_gameView->setAssignedSeat(m_assignedSeat, m_isSpectator);
	m_ui->boardContainerLayout->addWidget(m_gameView);

	// Insert optional mode-specific controls (e.g. Trap Chess setup or future modes)
	if (QWidget* modeControls = m_gameView->modeControlsWidget())
		m_ui->modeControlsLayout->addWidget(modeControls);
	else
		m_ui->modeControlsContainer->hide();

	connect(m_gameView, &GameView::actionSubmitted, this, [this](const std::vector<uint8_t>& actionData)
	{
		m_ui->feedbackLabel->hide();
		emit actionSubmitted(m_summary.roomId, actionData);
	});
	connect(m_gameView, &GameView::turnStatusChanged, this, [this](int currentSeat, bool gameOver)
	{
		m_currentSeat = currentSeat;
		m_gameOver = gameOver;
		refreshSidePanel();
	});

	connect(m_ui->acceptRequestButton, &QPushButton::clicked, this, [this]()
	{
		if (m_incomingRequestKind.has_value())
			emit respondToRequest(m_summary.roomId, *m_incomingRequestKind, true);
	});
	connect(m_ui->declineRequestButton, &QPushButton::clicked, this, [this]()
	{
		if (m_incomingRequestKind.has_value())
			emit respondToRequest(m_summary.roomId, *m_incomingRequestKind, false);
	});

	connect(m_ui->rematchButton, &QPushButton::clicked, this, [this]()
	{
		emit rematchRequested(m_summary.roomId);
	});
	connect(m_ui->offerDrawButton, &QPushButton::clicked, this, [this]()
	{
		emit offerDrawRequested(m_summary.roomId);
	});
	connect(m_ui->takebackButton, &QPushButton::clicked, this, [this]()
	{
		emit takebackRequested(m_summary.roomId);
	});
	connect(m_ui->resignButton, &QPushButton::clicked, this, [this]()
	{
		QPointer<GameWindow> self(this);
		const auto reply = QMessageBox::question(
			this,
			tr("Resign Game"),
			tr("Are you sure you want to resign?"),
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No);
		if (self && !m_skipClosePrompt && reply == QMessageBox::Yes)
			emit resignRequested(m_summary.roomId);
	});
	connect(m_ui->perspectiveCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index)
	{
		if (!m_isSpectator || index < 0)
			return;

		const int8_t seatIdx = static_cast<int8_t>(m_ui->perspectiveCombo->itemData(index).toInt());
		emit perspectiveChanged(m_summary.roomId, seatIdx);
	});

	refreshPerspectiveCombo();
	refreshClockDisplay();
	refreshSidePanel();
}

uint32_t GameWindow::roomId() const
{
	return m_summary.roomId;
}

bool GameWindow::isActiveGame() const
{
	return !m_isSpectator
		&& m_summary.status == Games::RoomStatus::Playing
		&& !m_gameOver;
}

void GameWindow::applyRoomInfo(const Games::RoomInfoMsg& info)
{
	const bool wasFinished = m_gameOver || (m_summary.status == Games::RoomStatus::Finished);
	m_summary = info.summary;
	m_assignedSeat = info.assignedSeat;
	m_isSpectator = info.isSpectator;
	m_gameView->setAssignedSeat(m_assignedSeat, m_isSpectator);
	m_ui->perspectiveContainer->setVisible(m_isSpectator);

	if (m_summary.status == Games::RoomStatus::Playing && wasFinished)
	{
		m_gameOver = false;
		m_incomingRequestKind.reset();
		m_ui->resultBanner->hide();
		m_ui->requestBar->hide();
		m_ui->feedbackLabel->hide();
	}
	else if (m_summary.status == Games::RoomStatus::Finished)
	{
		m_gameOver = true;
	}

	updateWindowTitle();
	refreshPerspectiveCombo();
	refreshClockDisplay();
	refreshSidePanel();
}

void GameWindow::updateRoomSummary(const Games::RoomSummary& summary)
{
	m_summary = summary;
	if (m_summary.status == Games::RoomStatus::Finished)
		m_gameOver = true;
	updateWindowTitle();
	refreshPerspectiveCombo();
	refreshClockDisplay();
	refreshSidePanel();
}

void GameWindow::applyGameView(const Games::GameViewMsg& msg)
{
	m_gameView->applyViewData(msg.viewData);
}

void GameWindow::applyGameOver(const Games::GameOverMsg& msg)
{
	m_gameOver = true;
	m_summary.status = Games::RoomStatus::Finished;
	m_incomingRequestKind.reset();
	m_ui->requestBar->hide();

	const QString reasonStr = formatEndReason(msg.endReason);
	QString bannerText;
	if (msg.winnerSeat < 0)
		bannerText = tr("Draw (%1)").arg(reasonStr);
	else if (!m_isSpectator && msg.winnerSeat == m_assignedSeat)
		bannerText = tr("You won! (%1)").arg(reasonStr);
	else if (!m_isSpectator)
		bannerText = tr("You lost (%1)").arg(reasonStr);
	else
		bannerText = tr("%1 won (%2)").arg(seatDisplayName(msg.winnerSeat), reasonStr);

	m_ui->resultBanner->setText(bannerText);
	m_ui->resultBanner->show();
	m_clockActiveSeat = -1;
	m_clockTimer.stop();
	refreshClockDisplay();
	refreshSidePanel();
}

void GameWindow::applyClockUpdate(const Games::ClockUpdateMsg& msg)
{
	m_clockBaseMs = msg.remainingMs;
	m_clockActiveSeat = msg.activeSeat;
	m_clockElapsed.restart();

	const bool hasClock = !m_clockBaseMs.empty();
	m_ui->clockContainer->setVisible(hasClock);
	if (hasClock && m_clockActiveSeat >= 0 && !m_gameOver)
		m_clockTimer.start();
	else
		m_clockTimer.stop();

	refreshClockDisplay();
}

void GameWindow::showActionRejected(const QString& reason)
{
	m_ui->feedbackLabel->setStyleSheet("color: #d9534f;");
	m_ui->feedbackLabel->setText(reason);
	m_ui->feedbackLabel->show();
}

void GameWindow::applyRequestState(const Games::RequestStateMsg& msg)
{
	const QString requester = QString::fromUtf8(msg.requesterUsername.c_str());
	const QString kindStr = formatRequestKind(msg.kind);

	if (msg.status == Games::RequestStatus::Pending)
	{
		const bool isFromMe = !m_isSpectator && (requester.compare(m_localUsername, Qt::CaseInsensitive) == 0);
		if (isFromMe)
		{
			m_ui->feedbackLabel->setStyleSheet("");
			m_ui->feedbackLabel->setText(tr("Waiting for opponent to respond to %1...").arg(kindStr));
			m_ui->feedbackLabel->show();
		}
		else if (!m_isSpectator)
		{
			m_incomingRequestKind = msg.kind;
			m_ui->requestLabel->setText(tr("%1 requested: %2").arg(requester, kindStr));
			m_ui->requestBar->show();
		}

		return;
	}

	m_incomingRequestKind.reset();
	m_ui->requestBar->hide();

	if (msg.status == Games::RequestStatus::Accepted)
	{
		m_ui->feedbackLabel->setStyleSheet("");
		m_ui->feedbackLabel->setText(tr("%1 accepted.").arg(kindStr));
		m_ui->feedbackLabel->show();
	}
	else if (msg.status == Games::RequestStatus::Declined)
	{
		m_ui->feedbackLabel->setStyleSheet("color: #d9534f;");
		m_ui->feedbackLabel->setText(tr("%1 declined.").arg(kindStr));
		m_ui->feedbackLabel->show();
	}
	else if (msg.status == Games::RequestStatus::Expired)
	{
		m_ui->feedbackLabel->hide();
	}
}

void GameWindow::forceCloseWithoutPrompt()
{
	m_skipClosePrompt = true;
	m_clockTimer.stop();
	close();
}

void GameWindow::closeEvent(QCloseEvent* event)
{
	if (!m_skipClosePrompt && isActiveGame())
	{
		QPointer<GameWindow> self(this);
		const auto reply = QMessageBox::question(
			this,
			tr("Leave Active Game"),
			tr("Closing this window will resign the active game. Continue?"),
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No);
		if (!self)
		{
			event->accept();

			return;
		}
		if (m_skipClosePrompt)
		{
			m_clockTimer.stop();
			event->accept();

			return;
		}
		if (reply != QMessageBox::Yes)
		{
			event->ignore();

			return;
		}
	}

	m_clockTimer.stop();
	if (!m_skipClosePrompt)
		emit leaveRequested(m_summary.roomId);

	event->accept();
}

void GameWindow::updateWindowTitle()
{
	const QString gameName = m_catalogEntry.has_value()
		? QString::fromUtf8(m_catalogEntry->gameName.c_str())
		: tr("Game");
	const QString modeName = m_catalogEntry.has_value()
		? QString::fromUtf8(m_catalogEntry->modeName.c_str())
		: QString();

	QString title = tr("Room #%1 — %2").arg(m_summary.roomId).arg(gameName);
	if (!modeName.isEmpty())
		title += QString(" (%1)").arg(modeName);
	if (m_isSpectator)
		title += tr(" [Spectator]");

	setWindowTitle(title);
}

void GameWindow::refreshSidePanel()
{
	QStringList lines;
	for (int i = 0; i < static_cast<int>(m_summary.seats.size()); ++i)
	{
		QString line = QString("%1: %2").arg(seatLabel(i), seatDisplayName(i));
		if (!m_isSpectator && i == m_assignedSeat)
			line += tr(" (You)");
		lines.append(line);
	}
	if (m_summary.spectatorCount > 0)
		lines.append(tr("Spectators: %1").arg(m_summary.spectatorCount));

	m_ui->playersLabel->setText(lines.join('\n'));

	if (m_summary.status == Games::RoomStatus::Waiting)
		m_ui->turnLabel->setText(tr("Waiting for opponent to join..."));
	else if (m_gameOver || m_summary.status == Games::RoomStatus::Finished)
		m_ui->turnLabel->setText(tr("Game finished."));
	else if (m_currentSeat == GameCore::kAnySeat)
		m_ui->turnLabel->setText(tr("Setup phase — both players acting."));
	else if (!m_isSpectator && m_currentSeat == m_assignedSeat)
		m_ui->turnLabel->setText(tr("Your turn (%1)").arg(seatLabel(m_assignedSeat)));
	else if (m_currentSeat >= 0)
		m_ui->turnLabel->setText(tr("%1's turn (%2)").arg(seatDisplayName(m_currentSeat), seatLabel(m_currentSeat)));
	else
		m_ui->turnLabel->setText(tr("Game starting..."));

	const bool canUseControls = !m_isSpectator && m_summary.status == Games::RoomStatus::Playing && !m_gameOver;
	m_ui->offerDrawButton->setEnabled(canUseControls);
	m_ui->takebackButton->setEnabled(canUseControls);
	m_ui->resignButton->setEnabled(canUseControls);

	const bool isFinished = m_gameOver || m_summary.status == Games::RoomStatus::Finished;
	bool allSeatsFilled = !m_summary.seats.empty();
	for (const auto& s : m_summary.seats)
	{
		if (s.empty())
		{
			allSeatsFilled = false;
			break;
		}
	}
	m_ui->rematchButton->setVisible(!m_isSpectator && isFinished);
	m_ui->rematchButton->setEnabled(!m_isSpectator && isFinished && allSeatsFilled);
}

void GameWindow::refreshClockDisplay()
{
	if (m_clockBaseMs.size() < 2)
		return;

	const qint64 elapsed = (m_clockActiveSeat >= 0 && m_clockElapsed.isValid() && !m_gameOver)
		? m_clockElapsed.elapsed()
		: 0;

	QLabel* labels[2] = { m_ui->seat0ClockLabel, m_ui->seat1ClockLabel };
	for (int seat = 0; seat < 2; ++seat)
	{
		uint32_t ms = m_clockBaseMs[static_cast<size_t>(seat)];
		if (seat == m_clockActiveSeat && elapsed > 0)
			ms = (static_cast<uint64_t>(elapsed) >= ms) ? 0u : static_cast<uint32_t>(ms - elapsed);

		const bool isTicking = (seat == m_clockActiveSeat && !m_gameOver);
		const bool isLow = (ms < 30000u);
		const QString text = QString("%1: %2").arg(seatLabel(seat), formatClockMs(ms));
		labels[seat]->setText(text);

		QString style = "padding: 4px 6px; border-radius: 4px;";
		if (isTicking)
			style += " font-weight: bold; border: 1px solid #2a82da;";
		else
			style += " border: 1px solid transparent;";
		if (isLow)
			style += " color: #d9534f;";
		labels[seat]->setStyleSheet(style);
	}
}

QString GameWindow::formatClockMs(uint32_t ms)
{
	if (ms < 20000u)
	{
		const uint32_t totalTenths = (ms + 99u) / 100u;
		const uint32_t secs = totalTenths / 10u;
		const uint32_t tenths = totalTenths % 10u;

		return QString("0:%1.%2").arg(secs, 2, 10, QChar('0')).arg(tenths);
	}

	const uint32_t totalSecs = (ms + 999u) / 1000u;
	const uint32_t mins = totalSecs / 60u;
	const uint32_t secs = totalSecs % 60u;

	return QString("%1:%2").arg(mins, 2, 10, QChar('0')).arg(secs, 2, 10, QChar('0'));
}

void GameWindow::refreshPerspectiveCombo()
{
	if (!m_isSpectator)
		return;

	const int prevData = (m_ui->perspectiveCombo->currentIndex() >= 0)
		? m_ui->perspectiveCombo->currentData().toInt()
		: -1;

	m_ui->perspectiveCombo->blockSignals(true);
	m_ui->perspectiveCombo->clear();
	m_ui->perspectiveCombo->addItem(tr("All (Omniscient)"), -1);
	for (int i = 0; i < static_cast<int>(m_summary.seats.size()); ++i)
	{
		m_ui->perspectiveCombo->addItem(
			QString("%1 (%2)").arg(seatLabel(i), seatDisplayName(i)),
			i);
	}

	const int idx = m_ui->perspectiveCombo->findData(prevData);
	m_ui->perspectiveCombo->setCurrentIndex(idx >= 0 ? idx : 0);
	m_ui->perspectiveCombo->blockSignals(false);
}

QString GameWindow::seatLabel(int seat) const
{
	if (m_catalogEntry.has_value()
		&& seat >= 0
		&& seat < static_cast<int>(m_catalogEntry->seatLabels.size()))
	{
		return QString::fromUtf8(m_catalogEntry->seatLabels[static_cast<size_t>(seat)].c_str());
	}

	return tr("Player %1").arg(seat + 1);
}

QString GameWindow::seatDisplayName(int seat) const
{
	if (seat >= 0 && seat < static_cast<int>(m_summary.seats.size()) && !m_summary.seats[static_cast<size_t>(seat)].empty())
		return QString::fromUtf8(m_summary.seats[static_cast<size_t>(seat)].c_str());

	return tr("<open>");
}

QString GameWindow::formatEndReason(uint8_t endReason)
{
	switch (static_cast<GameCore::EndReason>(endReason))
	{
	case GameCore::EndReason::Normal: return tr("Normal");
	case GameCore::EndReason::Resign: return tr("Resigned");
	case GameCore::EndReason::Timeout: return tr("Time out");
	case GameCore::EndReason::Disconnect: return tr("Disconnected");
	case GameCore::EndReason::DrawAgreed: return tr("Agreed");
	}

	return tr("Finished");
}

QString GameWindow::formatRequestKind(Games::RequestKind kind)
{
	switch (kind)
	{
	case Games::RequestKind::Draw: return tr("Draw offer");
	case Games::RequestKind::Takeback: return tr("Takeback");
	case Games::RequestKind::Rematch: return tr("Rematch");
	}

	return tr("Request");
}
