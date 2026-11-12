//vector3.h
#pragma once

#include "math.h"

class Vector3
{
public:
	float x, y, z;

	Vector3() : x(0.0f), y(0.0f), z(0.0f) {}
	Vector3(const Vector3& a) : x(a.x), y(a.y), z(a.z) {}
	Vector3(float nx, float ny, float nz) : x(nx), y(ny), z(nz) {}

	Vector3& operator=(const Vector3& a)
	{
		x = a.x;
		y = a.y;
		z = a.z;
		return *this;
	}

	bool operator==(const Vector3& a) const
	{
		return x == a.x && y == a.y && z == a.z;
	}

	bool operator !=(const Vector3& a) const
	{
		return !(*this == a);
	}

	void zero()
	{
		x = y = z = 0.0f;
	}

	Vector3 operator-() const
	{
		return Vector3(-x, -y, -z);
	}

	Vector3 operator+(const Vector3& a) const
	{
		return Vector3(x + a.x, y + a.y, z + a.z);
	}
	Vector3 operator-(const Vector3& a) const
	{
		return Vector3(x - a.x, y - a.y, z - a.z);
	}
	// ここを修正（元の値を変えないように）
	Vector3 operator*(float a) const  // constを追加
	{
		return Vector3(x * a, y * a, z * a);  // 中身を修正
	}
	Vector3 operator/(float a) const  // constを追加
	{
		float oneOverA = 1.0f / a;
		return Vector3(x * oneOverA, y * oneOverA, z * oneOverA);  // 中身を修正
	}
	// ここを追加（operator/ の直後あたり）
	Vector3& operator+=(const Vector3& a)
	{
		x += a.x; y += a.y; z += a.z;
		return *this;
	}
	Vector3& operator-=(const Vector3& a)
	{
		x -= a.x; y -= a.y; z -= a.z;
		return *this;
	}
	//正規化
	void normalize()
	{
		float length = sqrtf(x * x + y * y + z * z);
		if (length > 0.0f)
		{
			float oneOverLength = 1.0f / length;
			x *= oneOverLength;
			y *= oneOverLength;
			z *= oneOverLength;
		}
	}
	float length() const
	{
		return sqrtf(x * x + y * y + z * z);
	}
	// STEP: 非 const 左値参照だと一時オブジェクト(一時式の演算結果など)を
	// そのまま渡せない(コンパイルエラーになる)。dot()自体は
	// a/bを変更しないので const 参照にする。
	static float dot(const Vector3& a, const Vector3& b)
	{
		return a.x * b.x + a.y * b.y + a.z * b.z;
	}
	static Vector3 cross(const Vector3& a, const Vector3& b)
	{
		return Vector3(
			a.y * b.z - a.z * b.y,
			a.z * b.x - a.x * b.z,
			a.x * b.y - a.y * b.x
		);
	}
};