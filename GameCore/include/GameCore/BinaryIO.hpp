#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

namespace GameCore
{
	/// Sequential binary serializer for game actions and views.
	class BinaryWriter
	{
	public:
		template <typename T>
		void write(const T& value)
		{
			static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
			static_assert(!std::is_pointer_v<T>, "Pointers cannot be serialized");
			writeBytes(reinterpret_cast<const uint8_t*>(&value), sizeof(T));
		}

		void writeBytes(const uint8_t* data, size_t size)
		{
			if (size == 0)
				return;
			const size_t offset = m_buffer.size();
			m_buffer.resize(offset + size);
			std::memcpy(m_buffer.data() + offset, data, size);
		}

		void writeString(const std::string& str)
		{
			const uint32_t len = static_cast<uint32_t>(str.size());
			write(len);
			writeBytes(reinterpret_cast<const uint8_t*>(str.data()), len);
		}

		const std::vector<uint8_t>& data() const { return m_buffer; }
		std::vector<uint8_t> takeData() { return std::move(m_buffer); }
		size_t size() const { return m_buffer.size(); }

	private:
		std::vector<uint8_t> m_buffer;
	};

	/// Bounds-checked binary deserializer; read methods return false on underflow instead of throwing.
	class BinaryReader
	{
	public:
		BinaryReader(const uint8_t* data, size_t size)
			: m_data(data)
			, m_size(size)
		{
		}

		explicit BinaryReader(const std::vector<uint8_t>& buffer)
			: m_data(buffer.data())
			, m_size(buffer.size())
		{
		}

		template <typename T>
		bool read(T& out)
		{
			static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");
			static_assert(!std::is_pointer_v<T>, "Pointers cannot be deserialized");
			if (remaining() < sizeof(T))
				return false;
			std::memcpy(&out, m_data + m_offset, sizeof(T));
			m_offset += sizeof(T);

			return true;
		}

		bool readBytes(uint8_t* out, size_t size)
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

		bool readString(std::string& out, uint32_t maxLength = 65536)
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

		size_t remaining() const { return m_size - m_offset; }
		bool atEnd() const { return m_offset == m_size; }

	private:
		const uint8_t* m_data = nullptr;
		size_t m_size = 0;
		size_t m_offset = 0;
	};
} // namespace GameCore
