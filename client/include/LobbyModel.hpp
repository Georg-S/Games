#pragma once

#include <QAbstractTableModel>
#include <QString>

#include <cstdint>
#include <vector>

#include "Protocol.hpp"

/// Table model backing the lobby's server browser QTableView.
class LobbyModel : public QAbstractTableModel
{
	Q_OBJECT
public:
	enum Column
	{
		ColId = 0,
		ColGame,
		ColMode,
		ColHost,
		ColPlayers,
		ColSpectators,
		ColStatus,
		ColCount
	};

	explicit LobbyModel(QObject* parent = nullptr);

	void setCatalog(const std::vector<Games::CatalogEntry>& entries);
	void setRooms(std::vector<Games::RoomSummary> rooms);
	void upsertRoom(const Games::RoomSummary& summary);
	void removeRoom(uint32_t roomId);
	void clear();

	const Games::RoomSummary* roomAt(int row) const;
	const Games::RoomSummary* findRoom(uint32_t roomId) const;

	int rowCount(const QModelIndex& parent = QModelIndex()) const override;
	int columnCount(const QModelIndex& parent = QModelIndex()) const override;
	QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
	QString lookupGameName(uint16_t gameType, uint16_t mode) const;
	QString lookupModeName(uint16_t gameType, uint16_t mode) const;
	static QString formatPlayers(const Games::RoomSummary& room);
	static QString formatStatus(Games::RoomStatus status);

	std::vector<Games::CatalogEntry> m_catalog;
	std::vector<Games::RoomSummary> m_rooms;
};
