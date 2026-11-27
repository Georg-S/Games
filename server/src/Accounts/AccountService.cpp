#include "Accounts/AccountService.hpp"

#include <cctype>
#include <vector>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include "CommonUtility.hpp"

static constexpr size_t kSaltBytes = 16;
static constexpr size_t kHashBytes = 32;

AccountService::AccountService(IUserRepository& repository, uint32_t iterations)
	: m_repository(repository)
	, m_iterations(iterations)
{
}

std::string AccountService::validateUsername(const std::string& username)
{
	if (username.size() < kMinUsernameLength || username.size() > kMaxUsernameLength)
	{
		return "Username must be between "
			+ std::to_string(kMinUsernameLength) + " and "
			+ std::to_string(kMaxUsernameLength) + " characters.";
	}

	for (unsigned char c : username)
	{
		const bool allowed = std::isalnum(c) || c == '_' || c == '-';
		if (!allowed)
			return "Username may only contain letters, digits, '_' and '-'.";
	}

	return {};
}

std::string AccountService::validatePassword(const std::string& password)
{
	if (password.size() < kMinPasswordLength || password.size() > kMaxPasswordLength)
	{
		return "Password must be between "
			+ std::to_string(kMinPasswordLength) + " and "
			+ std::to_string(kMaxPasswordLength) + " characters.";
	}

	for (unsigned char c : password)
	{
		if (c < 0x20 || c == 0x7F)
			return "Password contains invalid control characters.";
	}

	return {};
}

AccountOpResult AccountService::registerUser(const std::string& username, const std::string& password)
{
	if (const std::string err = validateUsername(username); !err.empty())
		return { false, {}, err };
	if (const std::string err = validatePassword(password); !err.empty())
		return { false, {}, err };

	if (m_repository.findByUsername(username).has_value())
		return { false, {}, "Username is already taken." };

	std::string saltHex;
	std::string hashHex;
	if (!generateSaltHex(saltHex) || !deriveKeyHex(password, saltHex, m_iterations, hashHex))
		return { false, {}, "Internal cryptography error." };

	const UserRecord record{ username, saltHex, hashHex, m_iterations };
	if (!m_repository.addUser(record))
		return { false, {}, "Failed to save account." };

	return { true, username, {} };
}

AccountOpResult AccountService::authenticate(const std::string& username, const std::string& password) const
{
	const auto existing = m_repository.findByUsername(username);
	if (!existing.has_value() || !verifyPassword(password, *existing))
		return { false, {}, "Invalid username or password." };

	return { true, existing->username, {} };
}

AccountOpResult AccountService::changePassword(
	const std::string& username,
	const std::string& currentPassword,
	const std::string& newPassword)
{
	if (const std::string err = validatePassword(newPassword); !err.empty())
		return { false, {}, err };

	const auto existing = m_repository.findByUsername(username);
	if (!existing.has_value())
		return { false, {}, "Account not found." };

	if (!verifyPassword(currentPassword, *existing))
		return { false, {}, "Current password is incorrect." };

	std::string saltHex;
	std::string hashHex;
	if (!generateSaltHex(saltHex) || !deriveKeyHex(newPassword, saltHex, m_iterations, hashHex))
		return { false, {}, "Internal cryptography error." };

	UserRecord updated = *existing;
	updated.saltHex = std::move(saltHex);
	updated.hashHex = std::move(hashHex);
	updated.iterations = m_iterations;

	if (!m_repository.updateUser(updated))
		return { false, {}, "Failed to save updated password." };

	return { true, updated.username, {} };
}

bool AccountService::generateSaltHex(std::string& outSaltHex)
{
	unsigned char salt[kSaltBytes] = {};
	if (RAND_bytes(salt, static_cast<int>(kSaltBytes)) != 1)
		return false;

	outSaltHex = Games::bytesToHex(salt, kSaltBytes);

	return true;
}

bool AccountService::deriveKeyHex(
	const std::string& password,
	const std::string& saltHex,
	uint32_t iterations,
	std::string& outHashHex)
{
	std::vector<unsigned char> saltBytes;
	if (!Games::hexToBytes(saltHex, saltBytes) || saltBytes.empty())
		return false;

	unsigned char derived[kHashBytes] = {};
	const int ok = PKCS5_PBKDF2_HMAC(
		password.data(),
		static_cast<int>(password.size()),
		saltBytes.data(),
		static_cast<int>(saltBytes.size()),
		static_cast<int>(iterations),
		EVP_sha256(),
		static_cast<int>(kHashBytes),
		derived);
	if (ok != 1)
		return false;

	outHashHex = Games::bytesToHex(derived, kHashBytes);

	return true;
}

bool AccountService::verifyPassword(const std::string& password, const UserRecord& record)
{
	std::string candidateHex;
	if (!deriveKeyHex(password, record.saltHex, record.iterations, candidateHex))
		return false;

	std::vector<unsigned char> expectedBytes;
	std::vector<unsigned char> candidateBytes;
	if (!Games::hexToBytes(record.hashHex, expectedBytes) || !Games::hexToBytes(candidateHex, candidateBytes))
		return false;
	if (expectedBytes.size() != candidateBytes.size() || expectedBytes.empty())
		return false;

	return CRYPTO_memcmp(expectedBytes.data(), candidateBytes.data(), expectedBytes.size()) == 0;
}
