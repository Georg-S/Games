#include "games/GameViewFactory.hpp"

#include <QLabel>
#include <QVBoxLayout>

#include "GameCore/IGame.hpp"
#include "games/ConnectFourView.hpp"
#include "games/TicTacToeView.hpp"

/// Temporary placeholder view for Chess until Step 8 implements ChessView.
class PlaceholderGameView : public GameView
{
public:
	explicit PlaceholderGameView(const QString& title, QWidget* parent = nullptr)
		: GameView(parent)
	{
		setMinimumSize(360, 360);
		auto* layout = new QVBoxLayout(this);
		auto* label = new QLabel(title, this);
		label->setAlignment(Qt::AlignCenter);
		layout->addWidget(label);
	}

	void applyViewData(const std::vector<uint8_t>& /*viewData*/) override {}
};

GameView* createGameView(uint16_t gameType, QWidget* parent)
{
	switch (static_cast<GameCore::GameType>(gameType))
	{
	case GameCore::GameType::TicTacToe:
		return new TicTacToeView(parent);
	case GameCore::GameType::ConnectFour:
		return new ConnectFourView(parent);
	case GameCore::GameType::Chess:
		return new PlaceholderGameView(QObject::tr("Chess view coming in Step 8"), parent);
	}

	return new PlaceholderGameView(QObject::tr("Unsupported game type"), parent);
}
