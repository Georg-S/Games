#pragma once

#include <cstdint>
#include <string>

#include "Accounts/UserRepository.hpp"

/// Outcome of a register, login, or password-change operation.
struct AccountOpResult
{
	bool success = false;
	std::string canonicalUsername;
	std::string errorMessage;
};

/// Handles username/password validation, salted PBKDF2-HMAC-SHA256 hashing,
/// registration, authentication, and password changes via IUserRepository.
class AccountService
{
public:
	static constexpr uint32_t kDefaultIterations = 100000;
	static constexpr size_t kMinUsernameLength = 3;
	static constexpr size_t kMaxUsernameLength = 24;
	static constexpr size_t kMinPasswordLength = 6;
	static constexpr size_t kMaxPasswordLength = 128;

	explicit AccountService(IUserRepository& repository, uint32_t iterations = kDefaultIterations);

	AccountOpResult registerUser(const std::string& username, const std::string& password);
	AccountOpResult authenticate(const std::string& username, const std::string& password) const;
	AccountOpResult changePassword(
		const std::string& username,
		const std::string& currentPassword,
		const std::string& newPassword);

	static std::string validateUsername(const std::string& username);
	static std::string validatePassword(const std::string& password);

private:
	static bool deriveKeyHex(
		const std::string& password,
		const std::string& saltHex,
		uint32_t iterations,
		std::string& outHashHex);
	static bool generateSaltHex(std::string& outSaltHex);
	static bool verifyPassword(const std::string& password, const UserRecord& record);

	IUserRepository& m_repository;
	uint32_t m_iterations = kDefaultIterations;
};
