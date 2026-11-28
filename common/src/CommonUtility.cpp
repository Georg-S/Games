#include "CommonUtility.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>

namespace Games
{
	std::string bytesToHex(const unsigned char* data, size_t len)
	{
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out;
		out.reserve(len * 2);
		for (size_t i = 0; i < len; ++i)
		{
			out.push_back(kHex[(data[i] >> 4) & 0x0F]);
			out.push_back(kHex[data[i] & 0x0F]);
		}

		return out;
	}

	bool hexToBytes(const std::string& hex, std::vector<unsigned char>& out)
	{
		if (hex.size() % 2 != 0)
			return false;

		auto hexValue = [](char c) -> int
		{
			if (c >= '0' && c <= '9')
				return c - '0';
			if (c >= 'a' && c <= 'f')
				return 10 + (c - 'a');
			if (c >= 'A' && c <= 'F')
				return 10 + (c - 'A');

			return -1;
		};

		out.clear();
		out.reserve(hex.size() / 2);
		for (size_t i = 0; i < hex.size(); i += 2)
		{
			const int hi = hexValue(hex[i]);
			const int lo = hexValue(hex[i + 1]);
			if (hi < 0 || lo < 0)
				return false;
			out.push_back(static_cast<unsigned char>((hi << 4) | lo));
		}

		return true;
	}

	std::string trim(std::string str)
	{
		auto notSpace = [](unsigned char c) { return !std::isspace(c); };
		str.erase(str.begin(), std::find_if(str.begin(), str.end(), notSpace));
		str.erase(std::find_if(str.rbegin(), str.rend(), notSpace).base(), str.end());

		return str;
	}

	std::string toLower(std::string str)
	{
		std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c)
		{
			return static_cast<char>(std::tolower(c));
		});

		return str;
	}

	bool writeFileAtomically(const std::filesystem::path& filePath, const std::string& content)
	{
		std::error_code ec;
		if (filePath.has_parent_path())
			std::filesystem::create_directories(filePath.parent_path(), ec);

		const std::filesystem::path tempPath = filePath.string() + ".tmp";
		{
			std::ofstream out(tempPath, std::ios::trunc);
			if (!out.is_open())
				return false;

			out << content;
			out.flush();
			if (!out.good())
				return false;
		}

		// Replace target atomically where supported (Windows rename fails if target exists)
		std::filesystem::rename(tempPath, filePath, ec);
		if (ec)
		{
			std::error_code removeEc;
			std::filesystem::remove(filePath, removeEc);
			ec.clear();
			std::filesystem::rename(tempPath, filePath, ec);
		}

		return !ec;
	}
} // namespace Games
