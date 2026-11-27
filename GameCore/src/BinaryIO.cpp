#include "GameCore/BinaryIO.hpp"

namespace GameCore
{
	void BinaryWriter::writeBytes(const uint8_t* data, size_t size)
	{
		if (size == 0)
			return;
		const size_t offset = m_buffer.size();
		m_buffer.resize(offset + size);
		std::memcpy(m_buffer.data() + offset, data, size);
	}

	void BinaryWriter::writeString(const std::string& str)
	{
		const uint32_t len = static_cast<uint32_t>(str.size());
		write(len);
		writeBytes(reinterpret_cast<const uint8_t*>(str.data()), len);
	}

	const std::vector<uint8_t>& BinaryWriter::data() const
	{
		return m_buffer;
	}

	std::vector<uint8_t> BinaryWriter::takeData()
	{
		return std::move(m_buffer);
	}

	size_t BinaryWriter::size() const
	{
		return m_buffer.size();
	}

	BinaryReader::BinaryReader(const uint8_t* data, size_t size)
		: m_data(data)
		, m_size(size)
	{
	}

	BinaryReader::BinaryReader(const std::vector<uint8_t>& buffer)
		: m_data(buffer.data())
		, m_size(buffer.size())
	{
	}

	bool BinaryReader::readBytes(uint8_t* out, size_t size)
	{
		if (remaining() < size)
			return false;
		if (size > 0)
		{
			std::memcpy(out, m_data + m_offset, size);
			m_offset += size;
		}

		return true;
	}

	bool BinaryReader::readString(std::string& out, uint32_t maxLength)
	{
		uint32_t len = 0;
		if (!read(len))
			return false;
		if (len > maxLength || remaining() < len)
			return false;
		out.assign(reinterpret_cast<const char*>(m_data + m_offset), len);
		m_offset += len;

		return true;
	}

	size_t BinaryReader::remaining() const
	{
		return m_size - m_offset;
	}

	bool BinaryReader::atEnd() const
	{
		return m_offset == m_size;
	}
} // namespace GameCore
