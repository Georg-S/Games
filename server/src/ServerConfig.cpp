#include "ServerConfig.hpp"

#include <fstream>
#include <stdexcept>

#include "CommonUtility.hpp"

static void writeDefaultServerConfig(const std::filesystem::path& filePath, const ServerConfig& config)
{
	std::error_code fsEc;
	if (filePath.has_parent_path())
		std::filesystem::create_directories(filePath.parent_path(), fsEc);

	std::ofstream out(filePath);
	if (!out)
		return;

	out << "# GamesServer configuration\n"
		<< "[Server]\n"
		<< "ip = " << config.bindAddress << "\n"
		<< "port = " << config.port << "\n"
		<< "disconnect_forfeit_seconds = " << config.disconnectForfeitSeconds << "\n";
}

ServerConfig loadServerConfig(const std::filesystem::path& filePath)
{
	ServerConfig config;

	std::error_code fsEc;
	if (!std::filesystem::exists(filePath, fsEc))
	{
		writeDefaultServerConfig(filePath, config);

		return config;
	}

	std::ifstream in(filePath);
	if (!in)
		throw std::runtime_error("Failed to open server config file: " + filePath.string());

	std::string line;
	size_t lineNumber = 0;
	while (std::getline(in, line))
	{
		++lineNumber;
		const std::string trimmed = Games::trim(line);
		if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';' || trimmed[0] == '[')
			continue;

		const size_t eqPos = trimmed.find('=');
		if (eqPos == std::string::npos)
			throw std::runtime_error("Invalid line " + std::to_string(lineNumber) + " in " + filePath.string());

		const std::string key = Games::toLower(Games::trim(trimmed.substr(0, eqPos)));
		const std::string value = Games::trim(trimmed.substr(eqPos + 1));

		if (key == "ip" || key == "bindaddress" || key == "host")
		{
			config.bindAddress = value;
		}
		else if (key == "port")
		{
			const int parsedPort = std::stoi(value);
			if (parsedPort < 1 || parsedPort > 65535)
				throw std::out_of_range("Invalid port in " + filePath.string() + ": " + value);
			config.port = static_cast<uint16_t>(parsedPort);
		}
		else if (key == "disconnect_forfeit_seconds" || key == "disconnectforfeitseconds")
		{
			const int parsedSec = std::stoi(value);
			if (parsedSec < 1)
				throw std::out_of_range("Invalid disconnect_forfeit_seconds in " + filePath.string() + ": " + value);
			config.disconnectForfeitSeconds = static_cast<uint32_t>(parsedSec);
		}
	}

	return config;
}
