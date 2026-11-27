#pragma once

#include <QDialog>

#include <vector>

#include "Protocol.hpp"

class QComboBox;
class QLabel;
class QPushButton;

/// Modal dialog for configuring and creating a new game room from the server's GameCatalog.
class CreateRoomDialog : public QDialog
{
	Q_OBJECT
public:
	explicit CreateRoomDialog(QWidget* parent = nullptr);

	void setCatalog(const std::vector<Games::CatalogEntry>& entries);
	Games::CreateRoomMsg buildRequest() const;

private:
	void populateModesForSelectedGame();
	void updateSelectedModeDetails();
	void updateDifficultyVisibility();
	const Games::CatalogEntry* currentEntry() const;

	std::vector<Games::CatalogEntry> m_entries;
	QComboBox* m_gameCombo = nullptr;
	QComboBox* m_modeCombo = nullptr;
	QLabel* m_descriptionLabel = nullptr;
	QComboBox* m_opponentCombo = nullptr;
	QComboBox* m_difficultyCombo = nullptr;
	QComboBox* m_sideCombo = nullptr;
	QPushButton* m_createButton = nullptr;
};
