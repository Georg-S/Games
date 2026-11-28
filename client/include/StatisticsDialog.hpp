#pragma once

#include <QDialog>
#include <QString>

#include <memory>
#include <vector>

#include "ui_statisticsdialog.h"

#include "Protocol.hpp"

/// Modal/modeless dialog displaying overall (per game/mode/opponent kind) and head-to-head player statistics.
class StatisticsDialog : public QDialog
{
	Q_OBJECT
public:
	explicit StatisticsDialog(QWidget* parent = nullptr);

	/// Supplies the game catalog used to resolve (gameType, mode) IDs into readable names.
	void setCatalog(const std::vector<Games::CatalogEntry>& entries);

	/// Populates both the overall and head-to-head tables from a server StatsMsg response.
	void applyStats(const Games::StatsMsg& msg);

	/// Returns the currently entered opponent filter text (trimmed).
	QString currentOpponentFilter() const;

signals:
	/// Emitted when the user requests fresh stats (with optional opponent username filter).
	void refreshRequested(const QString& opponentFilter);

private:
	QString lookupGameName(uint16_t gameType, uint16_t mode) const;
	QString lookupModeName(uint16_t gameType, uint16_t mode) const;

	std::unique_ptr<Ui::StatisticsDialog> m_ui;
	std::vector<Games::CatalogEntry> m_catalog;
};
