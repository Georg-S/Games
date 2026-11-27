#include "games/GameView.hpp"

GameView::GameView(QWidget* parent)
	: QWidget(parent)
{
}

void GameView::setAssignedSeat(int seat, bool isSpectator)
{
	m_assignedSeat = seat;
	m_isSpectator = isSpectator;
	update();
}

QWidget* GameView::modeControlsWidget()
{
	return nullptr;
}
