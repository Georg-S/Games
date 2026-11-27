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

		void writeBytes(const uint8_t* data, size_t size);
		void writeString(const std::string& str);

		const std::vector<uint8_t>& data() const;
		std::vector<uint8_t> takeData();
		size_t size() const;

	private:
		std::vector<uint8_t> m_buffer;
	};

	/// Bounds-checked binary deserializer; read methods return false on underflow instead of throwing.
	class BinaryReader
	{
	public:
		BinaryReader(const uint8_t* data, size_t size);
		explicit BinaryReader(const std::vector<uint8_t>& buffer);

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

		bool readBytes(uint8_t* out, size_t size);
		bool readString(std::string& out, uint32_t maxLength = 65536);

		size_t remaining() const;
		bool atEnd() const;

	private:
		const uint8_t* m_data = nullptr;
		size_t m_size = 0;
		size_t m_offset = 0;
	};
} // namespace GameCore
