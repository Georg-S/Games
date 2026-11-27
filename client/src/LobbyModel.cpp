#include "LobbyModel.hpp"

#include <QStringList>

LobbyModel::LobbyModel(QObject* parent)
	: QAbstractTableModel(parent)
{
}

void LobbyModel::setCatalog(const std::vector<Games::CatalogEntry>& entries)
{
	m_catalog = entries;
	if (!m_rooms.empty())
		emit dataChanged(index(0, ColGame), index(static_cast<int>(m_rooms.size()) - 1, ColMode));
}

void LobbyModel::setRooms(std::vector<Games::RoomSummary> rooms)
{
	beginResetModel();
	m_rooms = std::move(rooms);
	endResetModel();
}

void LobbyModel::upsertRoom(const Games::RoomSummary& summary)
{
	for (size_t i = 0; i < m_rooms.size(); ++i)
	{
		if (m_rooms[i].roomId == summary.roomId)
		{
			m_rooms[i] = summary;
			const int row = static_cast<int>(i);
			emit dataChanged(index(row, 0), index(row, ColCount - 1));

			return;
		}
	}

	const int newRow = static_cast<int>(m_rooms.size());
	beginInsertRows(QModelIndex(), newRow, newRow);
	m_rooms.push_back(summary);
	endInsertRows();
}

void LobbyModel::removeRoom(uint32_t roomId)
{
	for (size_t i = 0; i < m_rooms.size(); ++i)
	{
		if (m_rooms[i].roomId == roomId)
		{
			const int row = static_cast<int>(i);
			beginRemoveRows(QModelIndex(), row, row);
			m_rooms.erase(m_rooms.begin() + static_cast<ptrdiff_t>(i));
			endRemoveRows();

			return;
		}
	}
}

void LobbyModel::clear()
{
	beginResetModel();
	m_rooms.clear();
	endResetModel();
}

const Games::RoomSummary* LobbyModel::roomAt(int row) const
{
	if (row < 0 || row >= static_cast<int>(m_rooms.size()))
		return nullptr;

	return &m_rooms[static_cast<size_t>(row)];
}

const Games::RoomSummary* LobbyModel::findRoom(uint32_t roomId) const
{
	for (const auto& room : m_rooms)
	{
		if (room.roomId == roomId)
			return &room;
	}

	return nullptr;
}

int LobbyModel::rowCount(const QModelIndex& parent) const
{
	if (parent.isValid())
		return 0;

	return static_cast<int>(m_rooms.size());
}

int LobbyModel::columnCount(const QModelIndex& parent) const
{
	if (parent.isValid())
		return 0;

	return ColCount;
}

QVariant LobbyModel::data(const QModelIndex& index, int role) const
{
	if (!index.isValid() || index.row() >= static_cast<int>(m_rooms.size()))
		return {};

	const auto& room = m_rooms[static_cast<size_t>(index.row())];
	if (role == Qt::DisplayRole)
	{
		switch (index.column())
		{
		case ColId: return QString("#%1").arg(room.roomId);
		case ColGame: return lookupGameName(room.gameType, room.mode);
		case ColMode: return lookupModeName(room.gameType, room.mode);
		case ColHost: return QString::fromUtf8(room.hostUsername.c_str());
		case ColPlayers: return formatPlayers(room);
		case ColSpectators: return static_cast<int>(room.spectatorCount);
		case ColStatus: return formatStatus(room.status);
		default: break;
		}
	}
	else if (role == Qt::TextAlignmentRole)
	{
		if (index.column() == ColId || index.column() == ColSpectators || index.column() == ColStatus)
			return static_cast<int>(Qt::AlignCenter);
	}

	return {};
}

QVariant LobbyModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
		return {};

	switch (section)
	{
	case ColId: return tr("ID");
	case ColGame: return tr("Game");
	case ColMode: return tr("Mode");
	case ColHost: return tr("Host");
	case ColPlayers: return tr("Players");
	case ColSpectators: return tr("Spectators");
	case ColStatus: return tr("Status");
	default: break;
	}

	return {};
}

QString LobbyModel::lookupGameName(uint16_t gameType, uint16_t mode) const
{
	for (const auto& entry : m_catalog)
	{
		if (entry.gameType == gameType && entry.mode == mode)
			return QString::fromUtf8(entry.gameName.c_str());
	}

	return tr("Game %1").arg(gameType);
}

QString LobbyModel::lookupModeName(uint16_t gameType, uint16_t mode) const
{
	for (const auto& entry : m_catalog)
	{
		if (entry.gameType == gameType && entry.mode == mode)
			return QString::fromUtf8(entry.modeName.c_str());
	}

	return tr("Mode %1").arg(mode);
}

QString LobbyModel::formatPlayers(const Games::RoomSummary& room)
{
	int filled = 0;
	QStringList names;
	for (const auto& seat : room.seats)
	{
		if (!seat.empty())
		{
			++filled;
			names.append(QString::fromUtf8(seat.c_str()));
		}
	}

	return QString("%1/%2 (%3)")
		.arg(filled)
		.arg(room.maxSeats)
		.arg(names.join(" vs "));
}

QString LobbyModel::formatStatus(Games::RoomStatus status)
{
	switch (status)
	{
	case Games::RoomStatus::Waiting: return tr("Waiting");
	case Games::RoomStatus::Playing: return tr("Playing");
	case Games::RoomStatus::Finished: return tr("Finished");
	}

	return {};
}
