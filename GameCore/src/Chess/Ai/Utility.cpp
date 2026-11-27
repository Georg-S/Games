#include "Utility.h"

#include "GameCore/BitUtility.hpp"
#include "GameCore/Chess/Utility.hpp"

int ceg::get_bit_index_lsb(uint64_t num)
{
	return GameCore::lowestBitIndex(num);
}

long long ceg::get_current_time_in_ms()
{
	auto current_time = std::chrono::system_clock::now();

	return std::chrono::time_point_cast<std::chrono::milliseconds>(current_time).time_since_epoch().count();
}

uint64_t ceg::get_lsb(uint64_t num)
{
	return GameCore::lowestBit(num);
}

void ceg::reset_lsb(uint64_t& num)
{
	GameCore::resetLowestBit(num);
}

bool ceg::is_number(char c)
{
	return (c >= '0') && (c <= '9');
}

void ceg::set_bit(uint64_t& num, int bit_index)
{
	GameCore::setBit(num, bit_index);
}

void ceg::set_bit(uint64_t& num, int x, int y)
{
	set_bit(num, to_linear_idx(x, y));
}

void ceg::clear_bit(uint64_t& num, int bit_index)
{
	GameCore::clearBit(num, bit_index);
}

void ceg::clear_bit(uint64_t& num, int x, int y)
{
	clear_bit(num, to_linear_idx(x, y));
}

std::vector<std::string> ceg::string_split(std::string str, const std::string& delimiter)
{
	return GameCore::chess::stringSplit(std::move(str), delimiter);
}

bool ceg::is_bit_set(uint64_t num, int bit_index)
{
	return GameCore::isBitSet(num, bit_index);
}

bool ceg::is_bit_set(uint64_t num, int x, int y)
{
	return is_bit_set(num, to_linear_idx(x, y));
}

int ceg::to_linear_idx(int x, int y)
{
	return x + y * 8;
}

void ceg::print_bit_board(uint64_t num)
{
	for (int y = 0; y < 8; y++)
	{
		for (int x = 0; x < 8; x++)
		{
			char c = is_bit_set(num, to_linear_idx(x, y)) ? '1' : '-';
			std::cout << c << " ";
		}
		std::cout << std::endl;
	}
	std::cout << std::endl;
}

uint64_t ceg::set_all_bits_in_direction(int pos_x, int pos_y, int dir_x, int dir_y, bool set_pos)
{
	uint64_t result = 0;
	while (in_board_bounds(pos_x) && in_board_bounds(pos_y))
	{
		if (set_pos)
			set_bit(result, pos_x, pos_y);
		pos_x += dir_x;
		pos_y += dir_y;
		set_pos = true;
	}

	return result;
}

uint64_t ceg::set_all_bits_in_direction_until_occupied(int index, int dir_x, int dir_y, uint64_t occupied)
{
	uint64_t result = 0;

	int x = index % 8 + dir_x;
	int y = index / 8 + dir_y;
	while (in_board_bounds(x) && in_board_bounds(y)) 
	{
		set_bit(result, x, y);
		if (is_bit_set(occupied, x, y))
			break;

		x += dir_x;
		y += dir_y;
	}

	return result;
}

bool ceg::in_board_bounds(int index)
{
	return index >= 0 && index < 8; ;
}

static uint64_t create_number(const std::vector<int>& bit_indices, const std::vector<int>& values) 
{
	uint64_t result = 0;
	for (int i = 0; i < bit_indices.size(); i++) 
	{
		if (values[i] == 1)
			ceg::set_bit(result, bit_indices[i]);
	}

	return result;
}

std::vector<uint64_t> ceg::get_every_bit_combination(const std::vector<int>& bit_indices)
{
	auto result = std::vector<uint64_t>();
	result.push_back(0);

	if(bit_indices.size() == 0)
		return result;

	std::vector<int> values = std::vector<int>(bit_indices.size());
	int index = 0;

	while (index < values.size())
	{
		if (values[index] == 0) 
		{
			values[index] = 1;
			index = 0;
			result.push_back(create_number(bit_indices, values));
		}
		else if (values[index] == 1) 
		{
			values[index] = 0;
			index++;
		}
	}

	return result;
}

std::vector<int> ceg::get_bit_indices(uint64_t num)
{
	std::vector<int> result = std::vector<int>();

	while (num != 0) 
	{
		result.push_back(ceg::get_bit_index_lsb(num));
		ceg::reset_lsb(num);
	}
	return result;
}
