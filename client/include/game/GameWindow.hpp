#pragma once

#include <QElapsedTimer>
#include <QString>
#include <QTimer>
#include <QWidget>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "Protocol.hpp"
#include "ui_gamewindow.h"

class GameView;

/// Top-level window representing one joined or spectated game room.
/// Layout is defined in gamewindow.ui; hosts a GameView on the left and players/controls on the right.
class GameWindow : public QWidget
{
	Q_OBJECT
public:
	GameWindow(
		const Games::RoomInfoMsg& roomInfo,
		const Games::CatalogEntry* catalogEntry,
		const QString& localUsername,
		QWidget* parent = nullptr);

	uint32_t roomId() const;

	/// Returns true when the local player is actively playing an unfinished game in this window.
	bool isActiveGame() const;

	void applyRoomInfo(const Games::RoomInfoMsg& info);
	void updateRoomSummary(const Games::RoomSummary& summary);
	void applyGameView(const Games::GameViewMsg& msg);
	void applyGameOver(const Games::GameOverMsg& msg);
	void applyClockUpdate(const Games::ClockUpdateMsg& msg);
	void showActionRejected(const QString& reason);
	void applyRequestState(const Games::RequestStateMsg& msg);

	/// Closes the window without prompting for resignation (e.g. on server disconnect).
	void forceCloseWithoutPrompt();

signals:
	void actionSubmitted(uint32_t roomId, const std::vector<uint8_t>& actionData);
	void resignRequested(uint32_t roomId);
	void offerDrawRequested(uint32_t roomId);
	void takebackRequested(uint32_t roomId);
	void rematchRequested(uint32_t roomId);
	void respondToRequest(uint32_t roomId, Games::RequestKind kind, bool accept);
	void perspectiveChanged(uint32_t roomId, int8_t seatIndex);
	void leaveRequested(uint32_t roomId);

protected:
	void closeEvent(QCloseEvent* event) override;

private:
	void refreshSidePanel();
	void refreshClockDisplay();
	void refreshPerspectiveCombo();
	void updateWindowTitle();
	QString seatLabel(int seat) const;
	QString seatDisplayName(int seat) const;
	static QString formatClockMs(uint32_t ms);
	static QString formatEndReason(uint8_t endReason);
	static QString formatRequestKind(Games::RequestKind kind);

	std::unique_ptr<Ui::GameWindow> m_ui;
	Games::RoomSummary m_summary;
	std::optional<Games::CatalogEntry> m_catalogEntry;
	QString m_localUsername;
	int m_assignedSeat = -1;
	bool m_isSpectator = false;
	int m_currentSeat = -2;
	bool m_gameOver = false;
	bool m_skipClosePrompt = false;
	std::optional<Games::RequestKind> m_incomingRequestKind;

	std::vector<uint32_t> m_clockBaseMs;
	int m_clockActiveSeat = -1;
	QElapsedTimer m_clockElapsed;
	QTimer m_clockTimer;

	GameView* m_gameView = nullptr;
};
