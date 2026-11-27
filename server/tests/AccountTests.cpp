#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <chrono>
#include <filesystem>
#include <string>

#include "Accounts/AccountService.hpp"
#include "Accounts/UserRepository.hpp"

static std::filesystem::path makeTempUsersFile(const std::string& tag)
{
	const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
	const auto dir = std::filesystem::temp_directory_path() / ("games_server_test_" + tag + "_" + std::to_string(stamp));
	std::filesystem::create_directories(dir);

	return dir / "users.dat";
}

struct TempFileGuard
{
	std::filesystem::path dir;
	~TempFileGuard()
	{
		std::error_code ec;
		std::filesystem::remove_all(dir, ec);
	}
};

TEST_CASE("AccountService registers, authenticates, and rejects invalid credentials")
{
	const auto usersFile = makeTempUsersFile("reg_auth");
	TempFileGuard guard{ usersFile.parent_path() };

	FileUserRepository repo(usersFile);
	AccountService accounts(repo, 2000); // Fast iteration count for unit tests

	// Invalid username / password rejected
	CHECK_FALSE(accounts.registerUser("ab", "password123").success);
	CHECK_FALSE(accounts.registerUser("bad user!", "password123").success);
	CHECK_FALSE(accounts.registerUser("Alice", "short").success);

	// Register succeeds
	const auto reg = accounts.registerUser("Alice", "secret123");
	REQUIRE(reg.success);
	CHECK(reg.canonicalUsername == "Alice");

	// Case-insensitive duplicate rejected
	CHECK_FALSE(accounts.registerUser("alice", "otherpass").success);
	CHECK_FALSE(accounts.registerUser("ALICE", "otherpass").success);

	// Login with correct password (even with different case) succeeds and returns canonical username
	const auto loginOk = accounts.authenticate("alice", "secret123");
	REQUIRE(loginOk.success);
	CHECK(loginOk.canonicalUsername == "Alice");

	// Wrong password or unknown user rejected
	CHECK_FALSE(accounts.authenticate("Alice", "wrongpass").success);
	CHECK_FALSE(accounts.authenticate("Bob", "secret123").success);
}

TEST_CASE("AccountService changes password and invalidates old password")
{
	const auto usersFile = makeTempUsersFile("chg_pass");
	TempFileGuard guard{ usersFile.parent_path() };

	FileUserRepository repo(usersFile);
	AccountService accounts(repo, 2000);

	REQUIRE(accounts.registerUser("Bob", "initialPass").success);
	const auto beforeRecord = repo.findByUsername("Bob");
	REQUIRE(beforeRecord.has_value());

	// Wrong current password rejected
	CHECK_FALSE(accounts.changePassword("Bob", "wrongCurrent", "newPass123").success);
	// Invalid new password rejected
	CHECK_FALSE(accounts.changePassword("Bob", "initialPass", "123").success);

	// Valid change succeeds
	const auto changed = accounts.changePassword("Bob", "initialPass", "newPass123");
	REQUIRE(changed.success);

	// Old password fails, new password works, and salt was rotated
	CHECK_FALSE(accounts.authenticate("Bob", "initialPass").success);
	CHECK(accounts.authenticate("Bob", "newPass123").success);

	const auto afterRecord = repo.findByUsername("Bob");
	REQUIRE(afterRecord.has_value());
	CHECK(afterRecord->saltHex != beforeRecord->saltHex);
	CHECK(afterRecord->hashHex != beforeRecord->hashHex);
}

TEST_CASE("FileUserRepository persists accounts across reload from disk")
{
	const auto usersFile = makeTempUsersFile("persist");
	TempFileGuard guard{ usersFile.parent_path() };

	{
		FileUserRepository repo(usersFile);
		AccountService accounts(repo, 2000);
		REQUIRE(accounts.registerUser("PlayerOne", "passOne123").success);
		REQUIRE(accounts.registerUser("PlayerTwo", "passTwo123").success);
		REQUIRE(accounts.changePassword("PlayerOne", "passOne123", "updatedPass99").success);
	}

	// Reload from disk in a fresh repository instance
	FileUserRepository reloadedRepo(usersFile);
	AccountService reloadedAccounts(reloadedRepo, 2000);

	CHECK_FALSE(reloadedAccounts.authenticate("PlayerOne", "passOne123").success);
	CHECK(reloadedAccounts.authenticate("playerone", "updatedPass99").success);
	CHECK(reloadedAccounts.authenticate("PlayerTwo", "passTwo123").success);
}
