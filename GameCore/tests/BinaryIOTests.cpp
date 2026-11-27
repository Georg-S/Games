#include "doctest.h"

#include <cstdint>
#include <optional>
#include <string>

#include "GameCore/BinaryIO.hpp"
#include "GameCore/Result.hpp"

using namespace GameCore;

TEST_CASE("BinaryWriter and BinaryReader round-trip primitives and strings")
{
	BinaryWriter writer;
	writer.write(uint8_t{ 7 });
	writer.write(int32_t{ -42 });
	writer.writeString("hello gamecore");
	writer.writeString("");

	BinaryReader reader(writer.data());
	uint8_t a = 0;
	int32_t b = 0;
	std::string s1;
	std::string s2 = "nonempty";

	REQUIRE(reader.read(a));
	REQUIRE(reader.read(b));
	REQUIRE(reader.readString(s1));
	REQUIRE(reader.readString(s2));
	CHECK(reader.atEnd());

	CHECK(a == 7);
	CHECK(b == -42);
	CHECK(s1 == "hello gamecore");
	CHECK(s2.empty());
}

TEST_CASE("BinaryReader rejects truncated buffers cleanly")
{
	BinaryWriter writer;
	writer.write(uint16_t{ 123 });

	BinaryReader reader(writer.data());
	uint32_t tooBig = 0;
	CHECK_FALSE(reader.read(tooBig));
	CHECK(reader.remaining() == 2);

	// Length-prefixed string claiming more bytes than remain
	BinaryWriter badStr;
	badStr.write(uint32_t{ 100 });
	badStr.write(uint8_t{ 'a' });
	BinaryReader badReader(badStr.data());
	std::string out;
	CHECK_FALSE(badReader.readString(out));
}

TEST_CASE("Optional GameResult serialization round-trip")
{
	SUBCASE("Empty result")
	{
		BinaryWriter writer;
		writeOptionalResult(std::nullopt, writer);

		BinaryReader reader(writer.data());
		std::optional<GameResult> res = GameResult::win(0);
		REQUIRE(readOptionalResult(reader, res));
		CHECK_FALSE(res.has_value());
		CHECK(reader.atEnd());
	}

	SUBCASE("Win result")
	{
		BinaryWriter writer;
		writeOptionalResult(GameResult::win(1, EndReason::Timeout), writer);

		BinaryReader reader(writer.data());
		std::optional<GameResult> res;
		REQUIRE(readOptionalResult(reader, res));
		REQUIRE(res.has_value());
		CHECK(*res == GameResult::win(1, EndReason::Timeout));
		CHECK(reader.atEnd());
	}

	SUBCASE("Draw result")
	{
		BinaryWriter writer;
		writeOptionalResult(GameResult::draw(EndReason::DrawAgreed), writer);

		BinaryReader reader(writer.data());
		std::optional<GameResult> res;
		REQUIRE(readOptionalResult(reader, res));
		REQUIRE(res.has_value());
		CHECK(res->isDraw());
		CHECK(res->reason == EndReason::DrawAgreed);
		CHECK(reader.atEnd());
	}
}
