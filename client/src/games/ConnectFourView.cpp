#include "games/ConnectFourView.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>

#include <algorithm>

#include "GameCore/BinaryIO.hpp"

ConnectFourView::ConnectFourView(QWidget* parent)
	: GameView(parent)
{
	setMinimumSize(420, 380);
	setMouseTracking(true);
}

void ConnectFourView::applyViewData(const std::vector<uint8_t>& viewData)
{
	GameCore::BinaryReader reader(viewData);
	GameCore::ConnectFourView decoded;
	if (!GameCore::ConnectFourView::read(reader, decoded))
		return;

	m_view = decoded;
	m_hasView = true;
	emit turnStatusChanged(m_view.currentSeat, m_view.result.has_value());
	update();
}

QRect ConnectFourView::boardRect() const
{
	constexpr int kCols = GameCore::cn4::kBoardWidth;
	constexpr int kRows = GameCore::cn4::kBoardHeight;
	const int margin = 16;
	const int availW = std::max(70, width() - 2 * margin);
	const int availH = std::max(70, height() - 2 * margin);

	// Reserve 1 extra row height at the top for the hover drop-preview disc
	const int cellSize = std::min(availW / kCols, availH / (kRows + 1));
	const int boardW = cellSize * kCols;
	const int boardH = cellSize * kRows;
	const int x = (width() - boardW) / 2;
	const int y = (height() - (boardH + cellSize)) / 2 + cellSize;

	return QRect(x, y, boardW, boardH);
}

int ConnectFourView::columnAtPoint(const QPoint& pt) const
{
	const QRect board = boardRect();
	if (pt.x() < board.left() || pt.x() >= board.right())
		return -1;

	const int col = (pt.x() - board.left()) * GameCore::cn4::kBoardWidth / board.width();
	if (col < 0 || col >= GameCore::cn4::kBoardWidth)
		return -1;

	return col;
}

bool ConnectFourView::isMyTurn() const
{
	return m_hasView
		&& !m_isSpectator
		&& !m_view.result.has_value()
		&& m_view.currentSeat == m_assignedSeat;
}

void ConnectFourView::paintEvent(QPaintEvent* /*event*/)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);

	const QPalette pal = palette();
	p.fillRect(rect(), pal.color(QPalette::Window));

	constexpr int kCols = GameCore::cn4::kBoardWidth;
	constexpr int kRows = GameCore::cn4::kBoardHeight;
	const QRect board = boardRect();
	const double cellSize = board.width() / static_cast<double>(kCols);

	// Draw hover preview disc above the hovered column
	if (isMyTurn() && m_hoverColumn >= 0 && m_hoverColumn < kCols)
	{
		const double pad = cellSize * 0.14;
		const QRectF previewRect(
			board.left() + m_hoverColumn * cellSize + pad,
			board.top() - cellSize + pad,
			cellSize - 2 * pad,
			cellSize - 2 * pad);
		QColor discColor = (m_assignedSeat == 0) ? QColor("#f1c40f") : QColor("#e74c3c");
		discColor.setAlpha(180);
		p.setPen(QPen(discColor.darker(125), 2.0));
		p.setBrush(discColor);
		p.drawEllipse(previewRect);
	}

	// Board frame
	p.setPen(QPen(QColor("#1a4f8a"), 2.0));
	p.setBrush(QColor("#2468b2"));
	p.drawRoundedRect(board.adjusted(-4, -4, 4, 4), 10, 10);

	// Slots & discs (row 0 = bottom, row 5 = top)
	const double pad = cellSize * 0.12;
	for (int row = 0; row < kRows; ++row)
	{
		const int drawRow = (kRows - 1) - row;
		for (int col = 0; col < kCols; ++col)
		{
			const QRectF slotRect(
				board.left() + col * cellSize + pad,
				board.top() + drawRow * cellSize + pad,
				cellSize - 2 * pad,
				cellSize - 2 * pad);

			const uint8_t cell = m_hasView ? m_view.cells[row * kCols + col] : 0;
			if (cell == static_cast<uint8_t>(GameCore::cn4::PlayerColor::YELLOW))
			{
				p.setPen(QPen(QColor("#b7950b"), 2.0));
				p.setBrush(QColor("#f1c40f"));
			}
			else if (cell == static_cast<uint8_t>(GameCore::cn4::PlayerColor::RED))
			{
				p.setPen(QPen(QColor("#922b21"), 2.0));
				p.setBrush(QColor("#e74c3c"));
			}
			else
			{
				p.setPen(QPen(QColor("#1a4f8a"), 1.5));
				p.setBrush(pal.color(QPalette::Base));
			}
			p.drawEllipse(slotRect);

			if (m_hasView && m_view.lastColumn == col && m_view.lastRow == row)
			{
				p.setPen(QPen(Qt::white, 3.0));
				p.setBrush(Qt::NoBrush);
				p.drawEllipse(slotRect.adjusted(3, 3, -3, -3));
			}
		}
	}
}

void ConnectFourView::mouseMoveEvent(QMouseEvent* event)
{
	const int col = columnAtPoint(event->pos());
	if (col != m_hoverColumn)
	{
		m_hoverColumn = col;
		update();
	}
}

void ConnectFourView::leaveEvent(QEvent* /*event*/)
{
	if (m_hoverColumn != -1)
	{
		m_hoverColumn = -1;
		update();
	}
}

void ConnectFourView::mousePressEvent(QMouseEvent* event)
{
	if (event->button() != Qt::LeftButton || !isMyTurn())
		return;

	const int col = columnAtPoint(event->pos());
	if (col < 0 || col >= GameCore::cn4::kBoardWidth)
		return;

	GameCore::BinaryWriter writer;
	GameCore::ConnectFourAction{ static_cast<uint8_t>(col) }.write(writer);
	emit actionSubmitted(writer.takeData());
}
