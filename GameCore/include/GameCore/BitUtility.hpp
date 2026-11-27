#pragma once

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <random>
#include <vector>

namespace GameCore
{
	int lowestBitIndex(uint32_t num);
	int lowestBitIndex(uint64_t num);

	template <typename T>
	void setBit(T& num, int index)
	{
		num |= T(1) << index;
	}

	template <typename T>
	void clearBit(T& num, int index)
	{
		num &= ~(T(1) << index);
	}

	template <typename T>
	T lowestBit(T num)
	{
		return num & (T(0) - num);
	}

	template <typename T>
	void resetLowestBit(T& num)
	{
		num &= (num - 1);
	}

	template <typename T>
	bool isBitSet(T num, int index)
	{
		return (num & (T(1) << index)) != 0;
	}

	template <typename T, typename ValueType>
	std::vector<T> getHighestValueElements(const std::vector<T>& elements, const std::vector<ValueType>& values)
	{
		assert(!elements.empty());
		assert(elements.size() == values.size());

		const ValueType highestValue = *std::max_element(values.begin(), values.end());
		std::vector<T> highestElements;
		for (size_t i = 0; i < elements.size(); ++i)
		{
			if (values[i] == highestValue)
				highestElements.emplace_back(elements[i]);
		}

		return highestElements;
	}

	template <typename T>
	const T& randomElement(const std::vector<T>& elements)
	{
		assert(!elements.empty());
		if (elements.size() == 1)
			return elements[0];

		thread_local std::mt19937 rng{ std::random_device{}() };
		std::uniform_int_distribution<size_t> dist(0, elements.size() - 1);

		return elements[dist(rng)];
	}
} // namespace GameCore
