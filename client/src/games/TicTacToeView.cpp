#include "games/TicTacToeView.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>

#include <algorithm>

#include "GameCore/BinaryIO.hpp"

TicTacToeView::TicTacToeView(QWidget* parent)
	: GameView(parent)
{
	setMinimumSize(320, 320);
	setMouseTracking(true);
}

void TicTacToeView::applyViewData(const std::vector<uint8_t>& viewData)
{
	GameCore::BinaryReader reader(viewData);
	GameCore::TicTacToeView decoded;
	if (!GameCore::TicTacToeView::read(reader, decoded))
		return;

	m_view = decoded;
	m_hasView = true;
	emit turnStatusChanged(m_view.currentSeat, m_view.result.has_value());
	update();
}

QRect TicTacToeView::boardRect() const
{
	const int margin = 20;
	const int side = std::max(60, std::min(width(), height()) - 2 * margin);
	const int x = (width() - side) / 2;
	const int y = (height() - side) / 2;

	return QRect(x, y, side, side);
}

int TicTacToeView::cellAtPoint(const QPoint& pt) const
{
	const QRect rect = boardRect();
	if (!rect.contains(pt))
		return -1;

	const int col = (pt.x() - rect.left()) * 3 / rect.width();
	const int row = (pt.y() - rect.top()) * 3 / rect.height();
	if (col < 0 || col >= 3 || row < 0 || row >= 3)
		return -1;

	return row * 3 + col;
}

bool TicTacToeView::isMyTurn() const
{
	return m_hasView
		&& !m_isSpectator
		&& !m_view.result.has_value()
		&& m_view.currentSeat == m_assignedSeat;
}

void TicTacToeView::paintEvent(QPaintEvent* /*event*/)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const QPalette pal = palette();
	p.fillRect(rect(), pal.color(QPalette::Window));

	const QRect board = boardRect();
	p.fillRect(board, pal.color(QPalette::Base));

	const double cellW = board.width() / 3.0;
	const double cellH = board.height() / 3.0;

	// Highlight last move and hover preview
	if (m_hasView && m_view.lastMove >= 0 && m_view.lastMove < 9)
	{
		const int lx = m_view.lastMove % 3;
		const int ly = m_view.lastMove / 3;
		const QRectF cellRect(board.left() + lx * cellW, board.top() + ly * cellH, cellW, cellH);
		QColor highlight = pal.color(QPalette::Highlight);
		highlight.setAlpha(45);
		p.fillRect(cellRect, highlight);
	}

	if (isMyTurn() && m_hoverCell >= 0 && m_hoverCell < 9 && m_view.cells[m_hoverCell] == 0)
	{
		const int hx = m_hoverCell % 3;
		const int hy = m_hoverCell / 3;
		const QRectF cellRect(board.left() + hx * cellW, board.top() + hy * cellH, cellW, cellH);
		QColor hover = pal.color(QPalette::Highlight);
		hover.setAlpha(28);
		p.fillRect(cellRect, hover);
	}

	// Grid lines
	QPen gridPen(pal.color(QPalette::Mid), 3.0);
	p.setPen(gridPen);
	p.drawRect(board);
	for (int i = 1; i < 3; ++i)
	{
		const int gx = static_cast<int>(board.left() + i * cellW);
		const int gy = static_cast<int>(board.top() + i * cellH);
		p.drawLine(gx, board.top(), gx, board.bottom());
		p.drawLine(board.left(), gy, board.right(), gy);
	}

	if (!m_hasView)
		return;

	// Pieces
	const double pad = std::min(cellW, cellH) * 0.22;
	const double stroke = std::max(4.0, std::min(cellW, cellH) * 0.08);

	for (int idx = 0; idx < 9; ++idx)
	{
		const uint8_t cell = m_view.cells[idx];
		if (cell == 0)
			continue;

		const int col = idx % 3;
		const int row = idx / 3;
		const QRectF r(
			board.left() + col * cellW + pad,
			board.top() + row * cellH + pad,
			cellW - 2 * pad,
			cellH - 2 * pad);

		if (cell == static_cast<uint8_t>(GameCore::ttt::PlayerColor::CROSS))
		{
			p.setPen(QPen(QColor("#3daee9"), stroke, Qt::SolidLine, Qt::RoundCap));
			p.drawLine(r.topLeft(), r.bottomRight());
			p.drawLine(r.topRight(), r.bottomLeft());
		}
		else if (cell == static_cast<uint8_t>(GameCore::ttt::PlayerColor::DOT))
		{
			p.setPen(QPen(QColor("#e74c3c"), stroke));
			p.setBrush(Qt::NoBrush);
			p.drawEllipse(r);
		}
	}
}

void TicTacToeView::mouseMoveEvent(QMouseEvent* event)
{
	const int cell = cellAtPoint(event->pos());
	if (cell != m_hoverCell)
	{
		m_hoverCell = cell;
		update();
	}
}

void TicTacToeView::leaveEvent(QEvent* /*event*/)
{
	if (m_hoverCell != -1)
	{
		m_hoverCell = -1;
		update();
	}
}

void TicTacToeView::mousePressEvent(QMouseEvent* event)
{
	if (event->button() != Qt::LeftButton || !isMyTurn())
		return;

	const int cell = cellAtPoint(event->pos());
	if (cell < 0 || cell >= 9 || m_view.cells[cell] != 0)
		return;

	GameCore::BinaryWriter writer;
	GameCore::TicTacToeAction{ static_cast<uint8_t>(cell) }.write(writer);
	emit actionSubmitted(writer.takeData());
}
