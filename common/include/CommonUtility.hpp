#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace Games
{
	/// Encodes raw bytes as a lowercase hexadecimal string.
	std::string bytesToHex(const unsigned char* data, size_t len);

	/// Decodes a hexadecimal string into raw bytes. Returns false on odd length or invalid hex digits.
	bool hexToBytes(const std::string& hex, std::vector<unsigned char>& out);

	/// Removes leading and trailing ASCII whitespace.
	std::string trim(std::string str);

	/// Returns an ASCII-lowercased copy of the string.
	std::string toLower(std::string str);

	/// Atomically writes `content` to `filePath` via a sibling `.tmp` file (creating parent directories if needed).
	bool writeFileAtomically(const std::filesystem::path& filePath, const std::string& content);
} // namespace Games
