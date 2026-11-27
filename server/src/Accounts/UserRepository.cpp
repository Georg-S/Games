#include "Accounts/UserRepository.hpp"

#include <fstream>
#include <sstream>
#include <system_error>
#include <vector>

#include "CommonUtility.hpp"

FileUserRepository::FileUserRepository(std::filesystem::path filePath)
	: m_filePath(std::move(filePath))
{
	loadFromDisk();
}

std::string FileUserRepository::normalizeUsernameKey(const std::string& username)
{
	return Games::toLower(username);
}

std::optional<UserRecord> FileUserRepository::findByUsername(const std::string& username) const
{
	const auto it = m_users.find(normalizeUsernameKey(username));
	if (it == m_users.end())
		return std::nullopt;

	return it->second;
}

bool FileUserRepository::addUser(const UserRecord& record)
{
	const std::string key = normalizeUsernameKey(record.username);
	if (m_users.find(key) != m_users.end())
		return false;

	m_users.emplace(key, record);
	if (!saveToDisk())
	{
		m_users.erase(key);

		return false;
	}

	return true;
}

bool FileUserRepository::updateUser(const UserRecord& record)
{
	const std::string key = normalizeUsernameKey(record.username);
	const auto it = m_users.find(key);
	if (it == m_users.end())
		return false;

	const UserRecord previous = it->second;
	it->second = record;
	if (!saveToDisk())
	{
		it->second = previous;

		return false;
	}

	return true;
}

void FileUserRepository::loadFromDisk()
{
	m_users.clear();

	std::ifstream file(m_filePath);
	if (!file.is_open())
		return;

	std::string line;
	while (std::getline(file, line))
	{
		line = Games::trim(std::move(line));
		if (line.empty() || line[0] == '#')
			continue;

		std::vector<std::string> parts;
		std::stringstream ss(line);
		std::string part;
		while (std::getline(ss, part, ':'))
			parts.push_back(part);

		if (parts.size() != 4)
			continue;

		try
		{
			UserRecord rec;
			rec.username = parts[0];
			rec.iterations = static_cast<uint32_t>(std::stoul(parts[1]));
			rec.saltHex = parts[2];
			rec.hashHex = parts[3];

			if (!rec.username.empty() && rec.iterations > 0 && !rec.saltHex.empty() && !rec.hashHex.empty())
				m_users[normalizeUsernameKey(rec.username)] = std::move(rec);
		}
		catch (const std::exception&)
		{
			continue;
		}
	}
}

bool FileUserRepository::saveToDisk() const
{
	std::error_code ec;
	if (m_filePath.has_parent_path())
		std::filesystem::create_directories(m_filePath.parent_path(), ec);

	const std::filesystem::path tempPath = m_filePath.string() + ".tmp";
	{
		std::ofstream out(tempPath, std::ios::trunc);
		if (!out.is_open())
			return false;

		out << "# GamesServer users (username:iterations:saltHex:hashHex)\n";
		for (const auto& [key, rec] : m_users)
			out << rec.username << ':' << rec.iterations << ':' << rec.saltHex << ':' << rec.hashHex << '\n';

		out.flush();
		if (!out.good())
			return false;
	}

	// Replace target atomically where supported (Windows rename fails if target exists)
	std::filesystem::rename(tempPath, m_filePath, ec);
	if (ec)
	{
		std::error_code removeEc;
		std::filesystem::remove(m_filePath, removeEc);
		ec.clear();
		std::filesystem::rename(tempPath, m_filePath, ec);
	}

	return !ec;
}
