#pragma once

#include "GameCore/ConnectFour/ConnectFourGame.hpp"
#include "games/GameView.hpp"

/// Interactive QPainter view for 7x6 Connect Four.
class ConnectFourView : public GameView
{
	Q_OBJECT
public:
	explicit ConnectFourView(QWidget* parent = nullptr);

	void applyViewData(const std::vector<uint8_t>& viewData) override;

protected:
	void paintEvent(QPaintEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void leaveEvent(QEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;

private:
	QRect boardRect() const;
	int columnAtPoint(const QPoint& pt) const;
	bool isMyTurn() const;

	GameCore::ConnectFourView m_view;
	bool m_hasView = false;
	int m_hoverColumn = -1;
};
