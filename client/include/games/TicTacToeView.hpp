#pragma once

#include "GameCore/TicTacToe/TicTacToeGame.hpp"
#include "games/GameView.hpp"

/// Interactive QPainter view for 3x3 Tic-Tac-Toe.
class TicTacToeView : public GameView
{
	Q_OBJECT
public:
	explicit TicTacToeView(QWidget* parent = nullptr);

	void applyViewData(const std::vector<uint8_t>& viewData) override;

protected:
	void paintEvent(QPaintEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void leaveEvent(QEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;

private:
	QRect boardRect() const;
	int cellAtPoint(const QPoint& pt) const;
	bool isMyTurn() const;

	GameCore::TicTacToeView m_view;
	bool m_hasView = false;
	int m_hoverCell = -1;
};
