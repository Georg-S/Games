#include "StatisticsDialog.hpp"

#include <QHeaderView>
#include <QTableWidgetItem>

static QTableWidgetItem* makeTextItem(const QString& text, Qt::Alignment alignment = Qt::AlignVCenter | Qt::AlignLeft)
{
	auto* item = new QTableWidgetItem(text);
	item->setTextAlignment(alignment);

	return item;
}

static QTableWidgetItem* makeNumericItem(uint32_t value)
{
	auto* item = new QTableWidgetItem();
	item->setData(Qt::DisplayRole, static_cast<qulonglong>(value));
	item->setTextAlignment(Qt::AlignCenter);

	return item;
}

static QString formatWinRate(uint32_t wins, uint32_t total)
{
	if (total == 0)
		return QStringLiteral("—");

	const double pct = (100.0 * static_cast<double>(wins)) / static_cast<double>(total);

	return QString("%1%").arg(pct, 0, 'f', 1);
}

StatisticsDialog::StatisticsDialog(QWidget* parent)
	: QDialog(parent)
	, m_ui(std::make_unique<Ui::StatisticsDialog>())
{
	m_ui->setupUi(this);

	auto configureTable = [](QTableWidget* table)
	{
		table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
		table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
		table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
	};
	configureTable(m_ui->overallTable);
	configureTable(m_ui->headToHeadTable);

	connect(m_ui->refreshButton, &QPushButton::clicked, this, [this]()
	{
		emit refreshRequested(currentOpponentFilter());
	});
	connect(m_ui->filterButton, &QPushButton::clicked, this, [this]()
	{
		emit refreshRequested(currentOpponentFilter());
	});
	connect(m_ui->opponentFilterEdit, &QLineEdit::returnPressed, this, [this]()
	{
		emit refreshRequested(currentOpponentFilter());
	});
	connect(m_ui->clearFilterButton, &QPushButton::clicked, this, [this]()
	{
		m_ui->opponentFilterEdit->clear();
		emit refreshRequested(QString());
	});
	connect(m_ui->closeButton, &QPushButton::clicked, this, &QDialog::accept);
}

void StatisticsDialog::setCatalog(const std::vector<Games::CatalogEntry>& entries)
{
	m_catalog = entries;
}

QString StatisticsDialog::currentOpponentFilter() const
{
	return m_ui->opponentFilterEdit->text().trimmed();
}

void StatisticsDialog::applyStats(const Games::StatsMsg& msg)
{
	const QString user = QString::fromUtf8(msg.username.c_str());
	m_ui->headerLabel->setText(user.isEmpty() ? tr("Statistics") : tr("Statistics for %1").arg(user));

	// Populate overall table
	m_ui->overallTable->setSortingEnabled(false);
	m_ui->overallTable->setRowCount(static_cast<int>(msg.overall.size()));

	uint32_t grandWins = 0;
	uint32_t grandLosses = 0;
	uint32_t grandDraws = 0;

	for (int row = 0; row < static_cast<int>(msg.overall.size()); ++row)
	{
		const auto& entry = msg.overall[static_cast<size_t>(row)];
		const uint32_t total = entry.wins + entry.losses + entry.draws;
		grandWins += entry.wins;
		grandLosses += entry.losses;
		grandDraws += entry.draws;

		const QString oppText = (entry.opponentKind == Games::OpponentKind::Ai) ? tr("AI") : tr("Human");

		m_ui->overallTable->setItem(row, 0, makeTextItem(lookupGameName(entry.gameType, entry.mode)));
		m_ui->overallTable->setItem(row, 1, makeTextItem(lookupModeName(entry.gameType, entry.mode)));
		m_ui->overallTable->setItem(row, 2, makeTextItem(oppText, Qt::AlignCenter));
		m_ui->overallTable->setItem(row, 3, makeNumericItem(entry.wins));
		m_ui->overallTable->setItem(row, 4, makeNumericItem(entry.losses));
		m_ui->overallTable->setItem(row, 5, makeNumericItem(entry.draws));
		m_ui->overallTable->setItem(row, 6, makeNumericItem(total));
		m_ui->overallTable->setItem(row, 7, makeTextItem(formatWinRate(entry.wins, total), Qt::AlignCenter));
	}
	m_ui->overallTable->setSortingEnabled(true);

	// Populate head-to-head table
	m_ui->headToHeadTable->setSortingEnabled(false);
	m_ui->headToHeadTable->setRowCount(static_cast<int>(msg.headToHead.size()));

	for (int row = 0; row < static_cast<int>(msg.headToHead.size()); ++row)
	{
		const auto& entry = msg.headToHead[static_cast<size_t>(row)];
		const uint32_t total = entry.wins + entry.losses + entry.draws;

		m_ui->headToHeadTable->setItem(row, 0, makeTextItem(QString::fromUtf8(entry.opponentUsername.c_str())));
		m_ui->headToHeadTable->setItem(row, 1, makeTextItem(lookupGameName(entry.gameType, entry.mode)));
		m_ui->headToHeadTable->setItem(row, 2, makeTextItem(lookupModeName(entry.gameType, entry.mode)));
		m_ui->headToHeadTable->setItem(row, 3, makeNumericItem(entry.wins));
		m_ui->headToHeadTable->setItem(row, 4, makeNumericItem(entry.losses));
		m_ui->headToHeadTable->setItem(row, 5, makeNumericItem(entry.draws));
		m_ui->headToHeadTable->setItem(row, 6, makeNumericItem(total));
		m_ui->headToHeadTable->setItem(row, 7, makeTextItem(formatWinRate(entry.wins, total), Qt::AlignCenter));
	}
	m_ui->headToHeadTable->setSortingEnabled(true);

	const uint32_t grandTotal = grandWins + grandLosses + grandDraws;
	if (grandTotal == 0)
	{
		m_ui->summaryLabel->setText(tr("No completed games recorded yet."));
	}
	else
	{
		m_ui->summaryLabel->setText(tr("Total: %1 games (%2 W / %3 L / %4 D — %5 win rate)")
			.arg(grandTotal)
			.arg(grandWins)
			.arg(grandLosses)
			.arg(grandDraws)
			.arg(formatWinRate(grandWins, grandTotal)));
	}
}

QString StatisticsDialog::lookupGameName(uint16_t gameType, uint16_t mode) const
{
	for (const auto& entry : m_catalog)
	{
		if (entry.gameType == gameType && entry.mode == mode)
			return QString::fromUtf8(entry.gameName.c_str());
	}

	return tr("Game %1").arg(gameType);
}

QString StatisticsDialog::lookupModeName(uint16_t gameType, uint16_t mode) const
{
	for (const auto& entry : m_catalog)
	{
		if (entry.gameType == gameType && entry.mode == mode)
			return QString::fromUtf8(entry.modeName.c_str());
	}

	return tr("Mode %1").arg(mode);
}
