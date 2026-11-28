#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

struct ServerConfig
{
	std::string bindAddress = "127.0.0.1";
	uint16_t port = 50000;
	uint32_t disconnectForfeitSeconds = 60;
};

/// Loads server configuration from an INI-style key=value file (e.g. config/server.ini).
/// If the file does not exist yet, writes a default config file and returns the defaults.
ServerConfig loadServerConfig(const std::filesystem::path& filePath);
