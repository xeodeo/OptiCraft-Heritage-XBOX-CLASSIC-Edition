#pragma once

#include "java/Type.h"
#include "java/String.h"
#include "platform/PlatformTuning.h"

class Random;

// net.minecraft.src.MathHelper
class MathHelper
{
public:
	MathHelper() = default;

	static float sin(float f);
	static float cos(float f);
	static float sqrt_float(float f);
	static float sqrt_double(double d);
	static int_t floor_float(float f);
	// Java 1.6.4 MathHelper.ceiling_float_int: used for the legacy short "Health" NBT and the
	// heart HUD now that health is a float.
	static int_t ceiling_float_int(float f);
	static int_t func_40346_b(double d);
	static int_t floor_double(double d);
	static long_t floor_double_long(double d);
	static float abs(float f);
	static int_t clamp_int(int_t value, int_t minimum, int_t maximum);
	static double abs_max(double d, double d1);
	static float clamp_float(float value, float minimum, float maximum);
	static int_t bucketInt(int_t i, int_t j);
	static bool stringNullOrLengthZero(const jstring &s);
	static int_t getRandomIntegerInRange(Random &random, int_t minimum, int_t maximum);
	static float wrapAngleTo180_float(float f);
	static double wrapAngleTo180_double(double d);

private:
	// Sized by PLATFORM_SIN_TABLE_BITS rather than vanilla's hardcoded 0x10000.
	// Normal desktop sets 16, which is the original 65536-entry table; low-end
	// profiles can shrink it through the platform tuning layer.
	static constexpr int_t SIN_TABLE_SIZE = 1 << PLATFORM_SIN_TABLE_BITS;
	static constexpr int_t SIN_TABLE_MASK = SIN_TABLE_SIZE - 1;

	static float SIN_TABLE[SIN_TABLE_SIZE];
	static bool initSinTable();
	static bool sinTableInitialized;
};
