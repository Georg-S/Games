#pragma once

#include <cmath>
#include <cstdlib>
#include <string>

namespace GameCore::chess
{
	/// Lightweight 2D coordinate/vector used for chess board positions and offsets.
	template <typename T>
	struct Vec2D
	{
		T x = 0;
		T y = 0;

		[[nodiscard]] T distanceSquared(const Vec2D<T>& other) const
		{
			const T xDiff = other.x - x;
			const T yDiff = other.y - y;

			return xDiff * xDiff + yDiff * yDiff;
		}

		[[nodiscard]] T dotProduct(const Vec2D<T>& other) const
		{
			return x * other.x + y * other.y;
		}

		[[nodiscard]] std::string toString() const
		{
			return "X: " + std::to_string(x) + " Y: " + std::to_string(y);
		}
	};

	template <typename T>
	[[nodiscard]] Vec2D<T> operator-(const Vec2D<T>& left, const Vec2D<T>& right)
	{
		return { left.x - right.x, left.y - right.y };
	}

	template <typename T>
	bool operator==(const Vec2D<T>& left, const Vec2D<T>& right)
	{
		return left.x == right.x && left.y == right.y;
	}

	template <typename T>
	bool operator!=(const Vec2D<T>& left, const Vec2D<T>& right)
	{
		return !(left == right);
	}

	template <typename T>
	[[nodiscard]] Vec2D<T> operator+(const Vec2D<T>& left, const Vec2D<T>& right)
	{
		return { left.x + right.x, left.y + right.y };
	}

	template <typename T>
	void operator+=(Vec2D<T>& left, const Vec2D<T>& right)
	{
		left.x += right.x;
		left.y += right.y;
	}

	template <typename T>
	void operator-=(Vec2D<T>& left, const Vec2D<T>& right)
	{
		left.x -= right.x;
		left.y -= right.y;
	}

	template <typename Scalar, typename T>
	[[nodiscard]] Vec2D<T> operator*(Scalar scalar, Vec2D<T> right)
	{
		right.x = static_cast<T>(right.x * scalar);
		right.y = static_cast<T>(right.y * scalar);

		return right;
	}

	template <typename T>
	[[nodiscard]] Vec2D<T> abs(const Vec2D<T>& vec)
	{
		return { std::abs(vec.x), std::abs(vec.y) };
	}
} // namespace GameCore::chess
