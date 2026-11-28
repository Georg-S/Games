#include "CreateRoomDialog.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

CreateRoomDialog::CreateRoomDialog(QWidget* parent)
	: QDialog(parent)
{
	setWindowTitle(tr("Create Game"));
	setModal(true);
	setMinimumWidth(440);

	auto* rootLayout = new QVBoxLayout(this);
	auto* form = new QFormLayout();

	m_gameCombo = new QComboBox(this);
	m_modeCombo = new QComboBox(this);
	m_descriptionLabel = new QLabel(this);
	m_descriptionLabel->setWordWrap(true);
	m_descriptionLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
	m_descriptionLabel->setMinimumHeight(68);
	m_opponentCombo = new QComboBox(this);
	m_difficultyCombo = new QComboBox(this);
	m_difficultyCombo->addItem(tr("Easy"), 1);
	m_difficultyCombo->addItem(tr("Normal"), 2);
	m_difficultyCombo->addItem(tr("Hard"), 3);
	m_difficultyCombo->setCurrentIndex(1);
	m_sideCombo = new QComboBox(this);

	m_clockCombo = new QComboBox(this);
	m_clockCombo->addItem(tr("None"), 0);
	m_clockCombo->addItem(tr("1+0 (Bullet)"), 1);
	m_clockCombo->addItem(tr("3+2 (Blitz)"), 2);
	m_clockCombo->addItem(tr("5+0 (Blitz)"), 3);
	m_clockCombo->addItem(tr("10+5 (Rapid)"), 4);
	m_clockCombo->addItem(tr("Custom..."), 5);

	m_customClockRow = new QWidget(this);
	auto* customLayout = new QHBoxLayout(m_customClockRow);
	customLayout->setContentsMargins(0, 0, 0, 0);
	m_customMinutesSpin = new QSpinBox(m_customClockRow);
	m_customMinutesSpin->setRange(1, 120);
	m_customMinutesSpin->setValue(5);
	m_customMinutesSpin->setSuffix(tr(" min"));
	m_customIncrementSpin = new QSpinBox(m_customClockRow);
	m_customIncrementSpin->setRange(0, 60);
	m_customIncrementSpin->setValue(3);
	m_customIncrementSpin->setSuffix(tr(" s inc"));
	customLayout->addWidget(m_customMinutesSpin);
	customLayout->addWidget(m_customIncrementSpin);
	m_customClockRow->hide();

	form->addRow(tr("Game:"), m_gameCombo);
	form->addRow(tr("Mode:"), m_modeCombo);
	form->addRow(tr("Description:"), m_descriptionLabel);
	form->addRow(tr("Opponent:"), m_opponentCombo);
	form->addRow(tr("AI Difficulty:"), m_difficultyCombo);
	form->addRow(tr("Side:"), m_sideCombo);
	form->addRow(tr("Time Control:"), m_clockCombo);
	form->addRow(QString(), m_customClockRow);
	rootLayout->addLayout(form);

	auto* buttons = new QHBoxLayout();
	buttons->addStretch();
	m_createButton = new QPushButton(tr("Create"), this);
	m_createButton->setDefault(true);
	auto* cancelButton = new QPushButton(tr("Cancel"), this);
	buttons->addWidget(m_createButton);
	buttons->addWidget(cancelButton);
	rootLayout->addLayout(buttons);

	connect(m_gameCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		[this](int) { populateModesForSelectedGame(); });
	connect(m_modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		[this](int) { updateSelectedModeDetails(); });
	connect(m_opponentCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		[this](int) { updateDifficultyVisibility(); });
	connect(m_clockCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
		[this](int) { updateClockVisibility(); });
	connect(m_createButton, &QPushButton::clicked, this, &QDialog::accept);
	connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);

	adjustSize();
}

void CreateRoomDialog::setCatalog(const std::vector<Games::CatalogEntry>& entries)
{
	m_entries = entries;
	m_gameCombo->blockSignals(true);
	m_gameCombo->clear();

	for (const auto& entry : m_entries)
	{
		const QVariant typeVar(static_cast<uint>(entry.gameType));
		if (m_gameCombo->findData(typeVar) < 0)
			m_gameCombo->addItem(QString::fromUtf8(entry.gameName.c_str()), typeVar);
	}
	m_gameCombo->blockSignals(false);

	populateModesForSelectedGame();
}

void CreateRoomDialog::populateModesForSelectedGame()
{
	m_modeCombo->blockSignals(true);
	m_modeCombo->clear();

	if (m_gameCombo->currentIndex() >= 0)
	{
		const uint16_t selectedType = static_cast<uint16_t>(m_gameCombo->currentData().toUInt());
		for (size_t i = 0; i < m_entries.size(); ++i)
		{
			if (m_entries[i].gameType == selectedType)
				m_modeCombo->addItem(QString::fromUtf8(m_entries[i].modeName.c_str()), static_cast<int>(i));
		}
	}
	m_modeCombo->blockSignals(false);

	updateSelectedModeDetails();
}

void CreateRoomDialog::updateSelectedModeDetails()
{
	const auto* entry = currentEntry();
	m_createButton->setEnabled(entry != nullptr);
	if (!entry)
	{
		m_descriptionLabel->clear();
		m_opponentCombo->clear();
		m_sideCombo->clear();

		return;
	}

	m_descriptionLabel->setText(QString::fromUtf8(entry->description.c_str()));

	m_opponentCombo->clear();
	m_opponentCombo->addItem(tr("Human"), static_cast<int>(Games::OpponentKind::Human));
	if (entry->supportsAi)
		m_opponentCombo->addItem(tr("AI"), static_cast<int>(Games::OpponentKind::Ai));

	m_sideCombo->clear();
	m_sideCombo->addItem(tr("Auto"), -1);
	for (size_t i = 0; i < entry->seatLabels.size(); ++i)
		m_sideCombo->addItem(QString::fromUtf8(entry->seatLabels[i].c_str()), static_cast<int>(i));

	updateDifficultyVisibility();
	updateClockVisibility();
}

void CreateRoomDialog::updateDifficultyVisibility()
{
	const auto* entry = currentEntry();
	const bool isAi = entry != nullptr
		&& m_opponentCombo->currentIndex() >= 0
		&& static_cast<Games::OpponentKind>(m_opponentCombo->currentData().toInt()) == Games::OpponentKind::Ai;

	m_difficultyCombo->clear();
	if (!isAi || entry->aiDifficultyLabels.empty())
	{
		m_difficultyCombo->addItem(tr("—"), 0);
		m_difficultyCombo->setEnabled(false);

		return;
	}

	for (size_t i = 0; i < entry->aiDifficultyLabels.size(); ++i)
	{
		m_difficultyCombo->addItem(
			QString::fromUtf8(entry->aiDifficultyLabels[i].c_str()),
			static_cast<int>(i + 1));
	}

	m_difficultyCombo->setCurrentIndex(static_cast<int>(entry->aiDifficultyLabels.size() / 2));
	m_difficultyCombo->setEnabled(entry->aiDifficultyLabels.size() > 1);
}

void CreateRoomDialog::updateClockVisibility()
{
	const auto* entry = currentEntry();
	const bool supportsClock = (entry != nullptr) && entry->supportsClock;
	m_clockCombo->setEnabled(supportsClock);
	if (!supportsClock)
		m_clockCombo->setCurrentIndex(0);

	const bool isCustom = supportsClock && (m_clockCombo->currentData().toInt() == 5);
	m_customClockRow->setVisible(isCustom);
}

const Games::CatalogEntry* CreateRoomDialog::currentEntry() const
{
	if (m_modeCombo->currentIndex() < 0)
		return nullptr;

	const int idx = m_modeCombo->currentData().toInt();
	if (idx < 0 || idx >= static_cast<int>(m_entries.size()))
		return nullptr;

	return &m_entries[static_cast<size_t>(idx)];
}

Games::CreateRoomMsg CreateRoomDialog::buildRequest() const
{
	Games::CreateRoomMsg req;
	if (const auto* entry = currentEntry())
	{
		req.gameType = entry->gameType;
		req.mode = entry->mode;
		req.opponentKind = static_cast<Games::OpponentKind>(m_opponentCombo->currentData().toInt());
		req.preferredSeat = static_cast<int8_t>(m_sideCombo->currentData().toInt());
		req.aiDifficulty = (req.opponentKind == Games::OpponentKind::Ai)
			? static_cast<uint8_t>(m_difficultyCombo->currentData().toInt())
			: uint8_t{ 0 };

		if (entry->supportsClock)
		{
			switch (m_clockCombo->currentData().toInt())
			{
			case 1: req.timeControl = { 60, 0 }; break;
			case 2: req.timeControl = { 180, 2 }; break;
			case 3: req.timeControl = { 300, 0 }; break;
			case 4: req.timeControl = { 600, 5 }; break;
			case 5:
				req.timeControl = {
					static_cast<uint32_t>(m_customMinutesSpin->value()) * 60u,
					static_cast<uint32_t>(m_customIncrementSpin->value())
				};
				break;
			default:
				req.timeControl = { 0, 0 };
				break;
			}
		}
	}

	return req;
}
