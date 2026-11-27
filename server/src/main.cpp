#include <exception>
#include <filesystem>
#include <iostream>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "GameServer.hpp"
#include "Protocol.hpp"
#include "ServerConfig.hpp"

static std::filesystem::path getExecutableDirectory()
{
#ifdef _WIN32
	std::wstring buffer(MAX_PATH, L'\0');
	while (true)
	{
		const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
		if (length == 0)
			throw std::runtime_error("Failed to determine server executable path");
		if (length < buffer.size())
		{
			buffer.resize(length);

			return std::filesystem::path(buffer).parent_path();
		}
		buffer.resize(buffer.size() * 2);
	}
#else
	return std::filesystem::read_symlink("/proc/self/exe").parent_path();
#endif
}

int main()
{
	// Keep free of Qt includes.
	std::cout << "GamesServer (protocol v" << Games::kProtocolVersion << ")\n";

	try
	{
		const std::filesystem::path exeDir = getExecutableDirectory();
		const std::filesystem::path configDir = exeDir / "config";
		const std::filesystem::path dataDir = exeDir / "data";
		const ServerConfig serverConfig = loadServerConfig(configDir / "server.ini");
		const net::TLSServerConfig tlsConfig{
			configDir / "server.crt",
			configDir / "server.key"
		};

		GameServer server(serverConfig.bindAddress, serverConfig.port, dataDir, tlsConfig);
		server.start();
		std::cout << "Listening with TLS on "
			<< serverConfig.bindAddress << ":" << serverConfig.port
			<< ". Press Enter to stop.\n";

		std::string line;
		std::getline(std::cin, line);
		server.stop();
	}
	catch (const std::exception& ex)
	{
		std::cerr << "Failed to start GamesServer: " << ex.what() << "\n";

		return 1;
	}

	return 0;
}
