/*
*	The built-ins that need nothing of the world (AirStrike 3D II's 0x41f290 … 0x41f7b0, `sleep`, `SetFlag`,
*	`ClearFlag`; docs/formats/rcsl.md). Vectors are passed as addresses of three cells, an axis as nine.
*
*	Arithmetic is float, one operation at a time, as the x87 does it with Direct3D's single-precision setting
*	(shortcut: assumes the sequels run the FPU at 24 bits; check CreateDevice's flags, and AirStrike 3D's OpenGL build
*	runs at 53).
*/

#include "airstrike/script/ScriptBuiltins.h"
#include "airstrike/script/ScriptMachine.h"

#include <cmath>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr double PI = 3.141592653589793;

		float toRadians(float degrees)		{ return float(double(float(double(degrees) * PI)) / 180.0); }
		float toDegrees(double radians)		{ return float(double(float(double(float(radians)) * 180.0)) / PI); }

		struct Vec
		{
			ScriptMemory& mMemory;
			uint32 mAddress;

			float get(int i) const			{ return mMemory.getFloat(mAddress + uint32(i) * 4); }
			void set(int i, float value)	{ mMemory.setFloat(mAddress + uint32(i) * 4, value); }
			float lengthSquared() const		{ return (get(1) * get(1) + get(0) * get(0)) + get(2) * get(2); }
		};

		Vec vec(ScriptMachine& vm, int argument)	{ return { vm.memory(), vm.argument(argument) }; }

		// VectorNormalize (0x416d40) and the vec_setlen variant (0x416dc0): scaled to `length` unless it is 0
		float scaleTo(Vec v, float length, bool normalize)
		{
			const float current = float(std::sqrt(v.lengthSquared()));
			if (current != 0.0f)
			{
				const float scale = normalize ? 1.0f / current : length / current;
				for (int i = 0; i < 3; ++i)
					v.set(i, v.get(i) * scale);
			}
			return current;
		}

		float positiveDegrees(float degrees)	{ return (degrees < 0.0f) ? float(double(degrees) + 360.0) : degrees; }
	}

	void defineMathBuiltins(ScriptMachine& vm)
	{
		vm.defineFunction("random", [](ScriptMachine& m) { m.setReturn(float(double(m.random()) * (1.0 / 32767.0))); });
		vm.defineFunction("crandom", [](ScriptMachine& m)
			{ m.setReturn((float(double(m.random()) * (1.0 / 32767.0)) - 0.5f) * 2.0f); });
		vm.defineFunction("sin", [](ScriptMachine& m) { m.setReturn(float(std::sin(toRadians(m.argumentFloat(0))))); });
		vm.defineFunction("cos", [](ScriptMachine& m) { m.setReturn(float(std::cos(toRadians(m.argumentFloat(0))))); });
		vm.defineFunction("tan", [](ScriptMachine& m) { m.setReturn(float(std::tan(toRadians(m.argumentFloat(0))))); });
		vm.defineFunction("atan", [](ScriptMachine& m) { m.setReturn(toDegrees(std::atan(m.argumentFloat(0)))); });
		vm.defineFunction("atan2", [](ScriptMachine& m)
			{ m.setReturn(toDegrees(std::atan2(m.argumentFloat(0), m.argumentFloat(1)))); });
		vm.defineFunction("abs", [](ScriptMachine& m) { m.setReturn(std::fabs(m.argumentFloat(0))); });
		vm.defineFunction("min", [](ScriptMachine& m)
			{
				const float a = m.argumentFloat(0), b = m.argumentFloat(1);
				m.setReturn((b < a || b == a || std::isnan(a) || std::isnan(b)) ? b : a);
			});
		vm.defineFunction("max", [](ScriptMachine& m)
			{
				const float a = m.argumentFloat(0), b = m.argumentFloat(1);
				m.setReturn((b < a) ? a : b);
			});
		vm.defineFunction("lerp", [](ScriptMachine& m)
			{ m.setReturn((m.argumentFloat(2) - m.argumentFloat(1)) * m.argumentFloat(0) + m.argumentFloat(1)); });
		vm.defineFunction("copysign", [](ScriptMachine& m)
			{ m.setReturn(float(std::copysign(double(m.argumentFloat(0)), double(m.argumentFloat(1))))); });
		vm.defineFunction("floor", [](ScriptMachine& m) { m.setReturn(float(std::floor(double(m.argumentFloat(0))))); });
		vm.defineFunction("floor2", [](ScriptMachine& m)
			{
				const float a = m.argumentFloat(0);
				m.setReturn(float(double(a) - float(std::fmod(double(a), double(m.argumentFloat(1))))));
			});
		vm.defineFunction("fmod", [](ScriptMachine& m)
			{ m.setReturn(float(std::fmod(double(m.argumentFloat(0)), double(m.argumentFloat(1))))); });

		vm.defineFunction("vec_copy", [](ScriptMachine& m)
			{
				Vec from = vec(m, 0), to = vec(m, 1);
				for (int i = 0; i < 3; ++i)
					to.set(i, from.get(i));
			});
		vm.defineFunction("vec_add", [](ScriptMachine& m)
			{
				Vec a = vec(m, 0), b = vec(m, 1), out = vec(m, 2);
				for (int i = 0; i < 3; ++i)
					out.set(i, a.get(i) + b.get(i));
			});
		vm.defineFunction("vec_sub", [](ScriptMachine& m)
			{
				Vec a = vec(m, 0), b = vec(m, 1), out = vec(m, 2);
				for (int i = 0; i < 3; ++i)
					out.set(i, a.get(i) - b.get(i));
			});
		vm.defineFunction("vec_ma", [](ScriptMachine& m)		// out = a + b × scale
			{
				Vec a = vec(m, 0), b = vec(m, 2), out = vec(m, 3);
				const float scale = m.argumentFloat(1);
				for (int i = 0; i < 3; ++i)
					out.set(i, b.get(i) * scale + a.get(i));
			});
		vm.defineFunction("vec_length", [](ScriptMachine& m) { m.setReturn(float(std::sqrt(vec(m, 0).lengthSquared()))); });
		vm.defineFunction("vec_norm", [](ScriptMachine& m) { m.setReturn(scaleTo(vec(m, 0), 0.0f, true)); });
		vm.defineFunction("vec_scale", [](ScriptMachine& m)
			{
				Vec v = vec(m, 0);
				const float scale = m.argumentFloat(1);
				for (int i = 0; i < 3; ++i)
					v.set(i, v.get(i) * scale);
			});
		vm.defineFunction("vec_setlen", [](ScriptMachine& m) { scaleTo(vec(m, 0), m.argumentFloat(1), false); });
		vm.defineFunction("vec_toyaw", [](ScriptMachine& m)		// x = 0 gives -90 whatever y is, as the original
			{
				Vec v = vec(m, 0);
				const float yaw = (v.get(0) == 0.0f) ? 0.0f : positiveDegrees(toDegrees(std::atan2(v.get(1), v.get(0))));
				m.setReturn(float(double(yaw) - 90.0));
			});
		vm.defineFunction("vec_toangles", [](ScriptMachine& m)	// 0x417010: (-pitch, 0, yaw - 90)
			{
				Vec v = vec(m, 0), out = vec(m, 1);
				float yaw = 0.0f, pitch = 0.0f;
				if (v.get(1) == 0.0f && v.get(0) == 0.0f)
					pitch = (v.get(2) > 0.0f) ? 90.0f : 270.0f;
				else
				{
					yaw = positiveDegrees(toDegrees(std::atan2(v.get(1), v.get(0))));
					const float forward = float(std::sqrt(v.get(0) * v.get(0) + v.get(1) * v.get(1)));
					pitch = positiveDegrees(toDegrees(std::atan2(v.get(2), forward)));
				}
				out.set(0, -pitch);
				out.set(1, 0.0f);
				out.set(2, float(double(yaw) - 90.0));
			});
		vm.defineFunction("ClearAxis", [](ScriptMachine& m)
			{
				Vec axis = vec(m, 0);
				for (int i = 0; i < 9; ++i)
					axis.set(i, (i % 4 == 0) ? 1.0f : 0.0f);
			});
		vm.defineFunction("AnglesToAxis", [](ScriptMachine& m)	// 0x416eb0, in its order of operations
			{
				Vec angles = vec(m, 0), axis = vec(m, 1);
				const float x = float(double(angles.get(0)) * 0.017453292519943295);
				const float y = float(double(angles.get(1)) * 0.017453292519943295);
				const float z = float(double(angles.get(2)) * 0.017453292519943295);
				const float sr = float(std::sin(double(x))), cr = float(std::cos(double(x)));
				const float sp = float(std::sin(double(y))), cp = float(std::cos(double(y)));
				const float sy = float(std::sin(double(z))), cy = float(std::cos(double(z)));
				const float spsr = sp * sr, spcr = sp * cr;
				axis.set(0, cy * cp);
				axis.set(1, sy * cp);
				axis.set(2, sp);
				axis.set(3, spsr * cy - sy * cr);
				axis.set(4, cy * cr + sy * spsr);
				axis.set(5, -sr * cp);
				axis.set(6, -sr * sy - cy * spcr);
				axis.set(7, cy * sr - sy * spcr);
				axis.set(8, cp * cr);
			});

		vm.defineFunction("sleep", [](ScriptMachine& m) { m.setDone(false); });		// with `timer t; wait sleep`: t seconds
		vm.defineFunction("SetFlag", [](ScriptMachine& m)
			{ m.setReturn(float(scriptTruncate(m.argumentFloat(1)) | scriptTruncate(m.argumentFloat(0)))); });
		vm.defineFunction("ClearFlag", [](ScriptMachine& m)
			{ m.setReturn(float(~scriptTruncate(m.argumentFloat(1)) & scriptTruncate(m.argumentFloat(0)))); });
	}

}
