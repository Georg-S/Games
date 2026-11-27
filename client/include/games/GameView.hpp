#pragma once

#include <QWidget>

#include <cstdint>
#include <vector>

/// Abstract QPainter-based game board widget embedded inside GameWindow.
/// Each game family subclasses GameView to decode its own GameCore view bytes and emit serialized actions.
class GameView : public QWidget
{
	Q_OBJECT
public:
	explicit GameView(QWidget* parent = nullptr);
	~GameView() override = default;

	virtual void setAssignedSeat(int seat, bool isSpectator);

	/// Decodes and renders the latest view payload sent by the server.
	virtual void applyViewData(const std::vector<uint8_t>& viewData) = 0;

	/// Optional game/mode-specific controls widget displayed in GameWindow's side panel
	/// (e.g. Trap Chess bomb setup or future mode-specific controls).
	virtual QWidget* modeControlsWidget();

signals:
	void actionSubmitted(const std::vector<uint8_t>& actionData);
	void turnStatusChanged(int currentSeat, bool gameOver);

protected:
	int m_assignedSeat = -1;
	bool m_isSpectator = false;
};
