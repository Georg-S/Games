#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>

/// Stored credential record for a single user account.
struct UserRecord
{
	std::string username;
	std::string saltHex;
	std::string hashHex;
	uint32_t iterations = 0;
};

/// Abstract persistence interface for user accounts (allows swapping file storage for a database later).
class IUserRepository
{
public:
	virtual ~IUserRepository() = default;

	/// Case-insensitive lookup by username.
	virtual std::optional<UserRecord> findByUsername(const std::string& username) const = 0;
	/// Inserts a new user. Returns false if the username already exists (case-insensitive) or persistence fails.
	virtual bool addUser(const UserRecord& record) = 0;
	/// Updates an existing user's record (e.g. after a password change). Returns false if not found or persistence fails.
	virtual bool updateUser(const UserRecord& record) = 0;
};

/// Plain-file implementation of IUserRepository (one "username:iterations:saltHex:hashHex" record per line).
/// Loaded once on construction; writes atomically via a temporary file before replacing the target.
class FileUserRepository : public IUserRepository
{
public:
	explicit FileUserRepository(std::filesystem::path filePath);

	std::optional<UserRecord> findByUsername(const std::string& username) const override;
	bool addUser(const UserRecord& record) override;
	bool updateUser(const UserRecord& record) override;

	static std::string normalizeUsernameKey(const std::string& username);

private:
	void loadFromDisk();
	bool saveToDisk() const;

	std::filesystem::path m_filePath;
	std::unordered_map<std::string, UserRecord> m_users; // keyed by lowercased username
};
