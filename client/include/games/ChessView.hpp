#pragma once

#include <QMap>
#include <QPixmap>
#include <QSoundEffect>

#include <optional>
#include <vector>

#include "GameCore/Chess/ChessGame.hpp"
#include "games/GameView.hpp"

class QLabel;
class QPushButton;

/// Interactive QPainter view for all Chess modes (Normal, Swap, Trap, Fog of War).
/// Supports flipped perspective for Black, legal-move highlights, promotion picker,
/// Trap Chess bomb setup controls, explosion feedback, and Fog of War masking.
class ChessView : public GameView
{
	Q_OBJECT
public:
	explicit ChessView(QWidget* parent = nullptr);
	~ChessView() override;

	void setAssignedSeat(int seat, bool isSpectator) override;
	void applyViewData(const std::vector<uint8_t>& viewData) override;
	QWidget* modeControlsWidget() override;

protected:
	void paintEvent(QPaintEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void hideEvent(QHideEvent* event) override;

private:
	QRect boardRect() const;
	bool isBoardFlipped() const;
	QPoint boardToDisplay(int bx, int by) const;
	std::optional<GameCore::chess::Position> pointToBoard(const QPoint& pt) const;

	void ensureSpritesCached(int squareSize);
	const QPixmap* spriteForPiece(char fenChar) const;
	bool isOwnPiece(char fenChar) const;
	bool hasBombAt(int x, int y) const;
	bool isLegalTarget(int x, int y) const;

	void handleSetupClick(const GameCore::chess::Position& pos);
	void handlePlayClick(const GameCore::chess::Position& pos);
	char promptPromotionPiece();
	void updateModeControls();

	GameCore::ChessView m_view;
	bool m_hasView = false;
	std::optional<GameCore::chess::Position> m_selected;
	std::vector<GameCore::chess::Position> m_legalTargets;

	int m_cachedSquareSize = 0;
	QMap<char, QPixmap> m_rawPieces;
	QMap<char, QPixmap> m_scaledPieces;
	QPixmap m_rawBomb;
	QPixmap m_scaledBomb;

	QWidget* m_modeControlsRoot = nullptr;
	QWidget* m_trapSetupPanel = nullptr;
	QLabel* m_trapCountLabel = nullptr;
	QPushButton* m_trapReadyButton = nullptr;

	QWidget* m_blindfoldPanel = nullptr;
	QLabel* m_blindfoldLastMoveLabel = nullptr;
	QLabel* m_blindfoldCheckLabel = nullptr;
	QLabel* m_blindfoldPeekStatusLabel = nullptr;
	QPushButton* m_peekRequestButton = nullptr;
	QWidget* m_peekResponseBar = nullptr;
	QPushButton* m_peekAcceptButton = nullptr;
	QPushButton* m_peekDeclineButton = nullptr;

	QSoundEffect m_moveSound;
	QSoundEffect m_captureSound;
};
