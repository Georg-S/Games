#include "games/ChessView.hpp"

#include <QDialog>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cctype>

#include "GameCore/BinaryIO.hpp"

ChessView::ChessView(QWidget* parent)
	: GameView(parent)
{
	setMinimumSize(420, 420);

	// Load raw piece & bomb sprites from Qt resources
	m_rawPieces['K'] = QPixmap(":/images/chess/King_white.png");
	m_rawPieces['Q'] = QPixmap(":/images/chess/Queen_white.png");
	m_rawPieces['R'] = QPixmap(":/images/chess/Rook_white.png");
	m_rawPieces['B'] = QPixmap(":/images/chess/Bishop_white.png");
	m_rawPieces['N'] = QPixmap(":/images/chess/Knight_white.png");
	m_rawPieces['P'] = QPixmap(":/images/chess/Pawn_white.png");
	m_rawPieces['k'] = QPixmap(":/images/chess/King_black.png");
	m_rawPieces['q'] = QPixmap(":/images/chess/Queen_black.png");
	m_rawPieces['r'] = QPixmap(":/images/chess/Rook_black.png");
	m_rawPieces['b'] = QPixmap(":/images/chess/Bishop_black.png");
	m_rawPieces['n'] = QPixmap(":/images/chess/Knight_black.png");
	m_rawPieces['p'] = QPixmap(":/images/chess/Pawn_black.png");
	m_rawBomb = QPixmap(":/images/chess/bomb.png");

	// Mode-specific controls panel for Trap Chess setup phase
	m_trapSetupPanel = new QWidget(this);
	auto* trapLayout = new QVBoxLayout(m_trapSetupPanel);
	trapLayout->setContentsMargins(0, 4, 0, 4);
	trapLayout->setSpacing(6);

	auto* hintLabel = new QLabel(tr("Click your pieces to place/remove bombs:"), m_trapSetupPanel);
	hintLabel->setWordWrap(true);
	m_trapCountLabel = new QLabel(m_trapSetupPanel);
	m_trapReadyButton = new QPushButton(tr("Ready"), m_trapSetupPanel);

	trapLayout->addWidget(hintLabel);
	trapLayout->addWidget(m_trapCountLabel);
	trapLayout->addWidget(m_trapReadyButton);
	m_trapSetupPanel->hide();

	connect(m_trapReadyButton, &QPushButton::clicked, this, [this]()
	{
		GameCore::BinaryWriter writer;
		GameCore::ChessAction::confirmSetup().write(writer);
		emit actionSubmitted(writer.takeData());
	});
}

void ChessView::setAssignedSeat(int seat, bool isSpectator)
{
	GameView::setAssignedSeat(seat, isSpectator);
	updateTrapSetupControls();
}

void ChessView::applyViewData(const std::vector<uint8_t>& viewData)
{
	GameCore::BinaryReader reader(viewData);
	GameCore::ChessView decoded;
	if (!GameCore::ChessView::read(reader, decoded))
		return;

	m_view = std::move(decoded);
	m_hasView = true;
	m_selected.reset();
	m_legalTargets.clear();

	updateTrapSetupControls();
	emit turnStatusChanged(m_view.currentSeat, m_view.result.has_value());
	update();
}

QWidget* ChessView::modeControlsWidget()
{
	return m_trapSetupPanel;
}

QRect ChessView::boardRect() const
{
	const int margin = 22;
	const int side = std::max(80, ((std::min(width(), height()) - 2 * margin) / 8) * 8);
	const int x = (width() - side) / 2;
	const int y = (height() - side) / 2;

	return QRect(x, y, side, side);
}

bool ChessView::isBoardFlipped() const
{
	return !m_isSpectator && m_assignedSeat == 1;
}

QPoint ChessView::boardToDisplay(int bx, int by) const
{
	if (isBoardFlipped())
		return QPoint(7 - bx, 7 - by);

	return QPoint(bx, by);
}

std::optional<GameCore::chess::Position> ChessView::pointToBoard(const QPoint& pt) const
{
	const QRect rect = boardRect();
	if (!rect.contains(pt))
		return std::nullopt;

	const int sqSize = rect.width() / 8;
	const int dx = (pt.x() - rect.left()) / sqSize;
	const int dy = (pt.y() - rect.top()) / sqSize;
	if (dx < 0 || dx >= 8 || dy < 0 || dy >= 8)
		return std::nullopt;

	if (isBoardFlipped())
		return GameCore::chess::Position{ 7 - dx, 7 - dy };

	return GameCore::chess::Position{ dx, dy };
}

void ChessView::ensureSpritesCached(int squareSize)
{
	if (squareSize <= 0 || squareSize == m_cachedSquareSize)
		return;

	m_cachedSquareSize = squareSize;
	const int pieceSize = std::max(12, static_cast<int>(squareSize * 0.88));
	for (auto it = m_rawPieces.cbegin(); it != m_rawPieces.cend(); ++it)
	{
		if (!it.value().isNull())
		{
			m_scaledPieces[it.key()] = it.value().scaled(
				pieceSize, pieceSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
		}
	}

	const int bombSize = std::max(12, static_cast<int>(squareSize * 0.44));
	if (!m_rawBomb.isNull())
	{
		m_scaledBomb = m_rawBomb.scaled(
			bombSize, bombSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	}
}

const QPixmap* ChessView::spriteForPiece(char fenChar) const
{
	const auto it = m_scaledPieces.constFind(fenChar);
	if (it == m_scaledPieces.cend())
		return nullptr;

	return &it.value();
}

bool ChessView::isOwnPiece(char fenChar) const
{
	if (fenChar == '\0' || m_isSpectator)
		return false;

	const unsigned char uc = static_cast<unsigned char>(fenChar);
	if (m_assignedSeat == 0)
		return std::isupper(uc) != 0;
	if (m_assignedSeat == 1)
		return std::islower(uc) != 0;

	return false;
}

bool ChessView::hasBombAt(int x, int y) const
{
	for (const auto& pos : m_view.bombs)
	{
		if (pos.x == x && pos.y == y)
			return true;
	}

	return false;
}

bool ChessView::isLegalTarget(int x, int y) const
{
	for (const auto& pos : m_legalTargets)
	{
		if (pos.x == x && pos.y == y)
			return true;
	}

	return false;
}

void ChessView::paintEvent(QPaintEvent* /*event*/)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setRenderHint(QPainter::SmoothPixmapTransform, true);

	const QPalette pal = palette();
	p.fillRect(rect(), pal.color(QPalette::Window));

	const QRect board = boardRect();
	const int sqSize = board.width() / 8;
	ensureSpritesCached(sqSize);

	const QColor lightSquare("#f0d9b5");
	const QColor darkSquare("#b58863");
	const QColor fogLight("#5a5d64");
	const QColor fogDark("#474a50");

	for (int by = 0; by < 8; ++by)
	{
		for (int bx = 0; bx < 8; ++bx)
		{
			const QPoint disp = boardToDisplay(bx, by);
			const QRect sqRect(board.left() + disp.x() * sqSize, board.top() + disp.y() * sqSize, sqSize, sqSize);
			const size_t idx = static_cast<size_t>(by * 8 + bx);
			const bool isLight = ((bx + by) % 2) == 0;
			const bool isVisible = !m_hasView || m_view.visible[idx] != 0;

			// Base square color (or Fog of War muted square)
			if (isVisible)
				p.fillRect(sqRect, isLight ? lightSquare : darkSquare);
			else
				p.fillRect(sqRect, isLight ? fogLight : fogDark);

			if (!m_hasView)
				continue;

			// Last move highlight
			if ((bx == m_view.lastMoveFromX && by == m_view.lastMoveFromY)
				|| (bx == m_view.lastMoveToX && by == m_view.lastMoveToY))
			{
				p.fillRect(sqRect, QColor(246, 246, 105, 130));
			}

			// Selected square highlight
			if (m_selected.has_value() && m_selected->x == bx && m_selected->y == by)
				p.fillRect(sqRect, QColor(42, 130, 218, 135));

			// Checked king highlight
			const char pieceChar = m_view.pieces[idx];
			if ((m_view.inCheckSeat == 0 && pieceChar == 'K')
				|| (m_view.inCheckSeat == 1 && pieceChar == 'k'))
			{
				p.fillRect(sqRect, QColor(231, 76, 60, 150));
			}

			// Piece sprite
			if (isVisible && pieceChar != '\0')
			{
				if (const QPixmap* sprite = spriteForPiece(pieceChar))
				{
					const int px = sqRect.left() + (sqSize - sprite->width()) / 2;
					const int py = sqRect.top() + (sqSize - sprite->height()) / 2;
					p.drawPixmap(px, py, *sprite);
				}
			}

			// Bomb overlay (Trap Chess) — drawn on a high-contrast badge over the piece
			if (hasBombAt(bx, by) && !m_scaledBomb.isNull())
			{
				const int badgeSize = std::max(m_scaledBomb.width(), m_scaledBomb.height()) + 4;
				const QRect badgeRect(sqRect.left() + 2, sqRect.top() + 2, badgeSize, badgeSize);
				p.setPen(QPen(QColor("#d9534f"), 1.5));
				p.setBrush(QColor(255, 255, 255, 225));
				p.drawEllipse(badgeRect);

				const int bxOff = badgeRect.left() + (badgeSize - m_scaledBomb.width()) / 2;
				const int byOff = badgeRect.top() + (badgeSize - m_scaledBomb.height()) / 2;
				p.drawPixmap(bxOff, byOff, m_scaledBomb);
			}

			// Explosion feedback ring (Trap Chess)
			if (bx == m_view.lastExplosionX && by == m_view.lastExplosionY)
			{
				p.setPen(QPen(QColor("#ff5722"), 4.0));
				p.setBrush(QColor(255, 87, 34, 65));
				p.drawEllipse(sqRect.adjusted(6, 6, -6, -6));
			}

			// Legal destination indicator
			if (isLegalTarget(bx, by))
			{
				if (pieceChar == '\0')
				{
					p.setPen(Qt::NoPen);
					p.setBrush(QColor(30, 30, 30, 85));
					const int r = std::max(5, sqSize / 6);
					p.drawEllipse(sqRect.center(), r, r);
				}
				else if (m_view.mode == GameCore::ChessMode::Swap && isOwnPiece(pieceChar))
				{
					p.setPen(QPen(QColor("#1abc9c"), 4.0));
					p.setBrush(Qt::NoBrush);
					p.drawEllipse(sqRect.adjusted(4, 4, -4, -4));
				}
				else
				{
					p.setPen(QPen(QColor(30, 30, 30, 110), 4.0));
					p.setBrush(Qt::NoBrush);
					p.drawEllipse(sqRect.adjusted(4, 4, -4, -4));
				}
			}
		}
	}

	// Board border & coordinate labels
	p.setPen(QPen(pal.color(QPalette::Mid), 2.0));
	p.setBrush(Qt::NoBrush);
	p.drawRect(board);

	QFont coordFont = font();
	coordFont.setPointSize(8);
	p.setFont(coordFont);
	p.setPen(pal.color(QPalette::Text));

	for (int i = 0; i < 8; ++i)
	{
		const int fileIdx = isBoardFlipped() ? (7 - i) : i;
		const char fileChar = static_cast<char>('a' + fileIdx);
		const QRect fileRect(board.left() + i * sqSize, board.bottom() + 2, sqSize, 18);
		p.drawText(fileRect, Qt::AlignCenter, QString(fileChar));

		const int rankNum = isBoardFlipped() ? (i + 1) : (8 - i);
		const QRect rankRect(board.left() - 20, board.top() + i * sqSize, 18, sqSize);
		p.drawText(rankRect, Qt::AlignCenter, QString::number(rankNum));
	}
}

void ChessView::mousePressEvent(QMouseEvent* event)
{
	if (!m_hasView || m_isSpectator || m_view.result.has_value())
		return;

	if (event->button() == Qt::RightButton)
	{
		m_selected.reset();
		m_legalTargets.clear();
		update();

		return;
	}

	if (event->button() != Qt::LeftButton)
		return;

	const auto boardPos = pointToBoard(event->pos());
	if (!boardPos.has_value())
		return;

	if (m_view.phase == GameCore::ChessPhase::Setup)
		handleSetupClick(*boardPos);
	else
		handlePlayClick(*boardPos);
}

void ChessView::handleSetupClick(const GameCore::chess::Position& pos)
{
	if (m_view.mode != GameCore::ChessMode::Trap)
		return;
	if (m_assignedSeat < 0 || m_assignedSeat > 1 || m_view.setupReady[m_assignedSeat])
		return;

	const char pieceChar = m_view.pieces[static_cast<size_t>(pos.y * 8 + pos.x)];
	if (!isOwnPiece(pieceChar))
		return;

	GameCore::BinaryWriter writer;
	if (hasBombAt(pos.x, pos.y))
		GameCore::ChessAction::removeBomb(pos.x, pos.y).write(writer);
	else
		GameCore::ChessAction::placeBomb(pos.x, pos.y).write(writer);

	emit actionSubmitted(writer.takeData());
}

void ChessView::handlePlayClick(const GameCore::chess::Position& pos)
{
	if (m_view.currentSeat != m_assignedSeat)
		return;

	const char clickedPiece = m_view.pieces[static_cast<size_t>(pos.y * 8 + pos.x)];

	if (m_selected.has_value())
	{
		if (*m_selected == pos)
		{
			m_selected.reset();
			m_legalTargets.clear();
			update();

			return;
		}

		if (isLegalTarget(pos.x, pos.y))
		{
			const char fromPiece = m_view.pieces[static_cast<size_t>(m_selected->y * 8 + m_selected->x)];
			const bool isSwap = (m_view.mode == GameCore::ChessMode::Swap) && isOwnPiece(clickedPiece);

			char promo = '\0';
			const bool fromIsPawn = (std::tolower(static_cast<unsigned char>(fromPiece)) == 'p');
			const bool toIsPawn = (std::tolower(static_cast<unsigned char>(clickedPiece)) == 'p');
			const int promoRank = (m_assignedSeat == 0) ? 0 : 7;

			if (!isSwap && fromIsPawn && pos.y == promoRank)
			{
				promo = promptPromotionPiece();
				if (promo == '\0')
					return;
			}
			else if (isSwap && ((fromIsPawn && pos.y == promoRank) || (toIsPawn && m_selected->y == promoRank)))
			{
				promo = promptPromotionPiece();
				if (promo == '\0')
					return;
			}

			GameCore::BinaryWriter writer;
			if (isSwap)
				GameCore::ChessAction::makeSwap(m_selected->x, m_selected->y, pos.x, pos.y, promo).write(writer);
			else
				GameCore::ChessAction::makeMove(m_selected->x, m_selected->y, pos.x, pos.y, promo).write(writer);

			m_selected.reset();
			m_legalTargets.clear();
			update();
			emit actionSubmitted(writer.takeData());

			return;
		}
	}

	// Select own piece and compute legal destinations via GameCore
	if (isOwnPiece(clickedPiece))
	{
		m_selected = pos;
		const GameCore::chess::Board reconstructed = m_view.toBoard();
		m_legalTargets = GameCore::ChessGame::legalDestinations(
			m_view.mode,
			reconstructed,
			GameCore::ChessGame::seatToColor(m_assignedSeat),
			pos);
		update();
	}
	else
	{
		m_selected.reset();
		m_legalTargets.clear();
		update();
	}
}

char ChessView::promptPromotionPiece()
{
	QDialog dialog(this);
	dialog.setWindowTitle(tr("Promote Pawn"));
	dialog.setModal(true);

	auto* layout = new QHBoxLayout(&dialog);
	char chosen = '\0';

	const char options[4] = { 'q', 'r', 'b', 'n' };
	const QString labels[4] = { tr("Queen"), tr("Rook"), tr("Bishop"), tr("Knight") };

	for (int i = 0; i < 4; ++i)
	{
		const char fenKey = (m_assignedSeat == 0)
			? static_cast<char>(std::toupper(static_cast<unsigned char>(options[i])))
			: options[i];
		auto* btn = new QPushButton(labels[i], &dialog);
		if (const auto it = m_rawPieces.constFind(fenKey); it != m_rawPieces.cend() && !it.value().isNull())
		{
			btn->setIcon(QIcon(it.value()));
			btn->setIconSize(QSize(36, 36));
		}
		connect(btn, &QPushButton::clicked, &dialog, [&dialog, &chosen, c = options[i]]()
		{
			chosen = c;
			dialog.accept();
		});
		layout->addWidget(btn);
	}

	dialog.exec();

	return chosen;
}

void ChessView::updateTrapSetupControls()
{
	const bool showSetup = m_hasView
		&& !m_isSpectator
		&& m_view.mode == GameCore::ChessMode::Trap
		&& m_view.phase == GameCore::ChessPhase::Setup
		&& (m_assignedSeat == 0 || m_assignedSeat == 1);

	m_trapSetupPanel->setVisible(showSetup);
	if (!showSetup)
		return;

	const int placed = static_cast<int>(m_view.bombs.size());
	const int required = static_cast<int>(m_view.maxBombs);
	const bool alreadyReady = m_view.setupReady[m_assignedSeat] != 0;

	if (alreadyReady)
	{
		m_trapCountLabel->setText(tr("Ready! Waiting for opponent..."));
		m_trapReadyButton->setEnabled(false);
	}
	else
	{
		m_trapCountLabel->setText(tr("Bombs placed: %1 / %2").arg(placed).arg(required));
		m_trapReadyButton->setEnabled(placed == required);
	}
}
