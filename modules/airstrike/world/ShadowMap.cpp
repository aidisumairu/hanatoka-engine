#include "airstrike/world/ShadowMap.h"

#include <algorithm>
#include <cmath>


namespace hanatoka::airstrike
{

	namespace
	{
		constexpr int RENDER_TARGET_SIZE = 512;
		constexpr float FAR_DEPTH = 99999.0f;		// the orthographic projection's far plane, the cleared depth
		constexpr int SHADOW_GREY = 0x99;			// added over the whole map: the silhouette's grey

		// A vertex's silhouette point: turned by the angle about z, then moved along the sun by its height
		std::array<float, 3> project(const ShadowShape& shape, const ModelVector& v)
		{
			const float x = v[0] * shape.mCos - v[1] * shape.mSin;
			const float y = shape.mCos * v[1] + v[0] * shape.mSin;
			return { v[2] * shape.mSunX + x, v[2] * shape.mSunY + y, v[2] };
		}

		// The skin's alpha at (u, v) (Direct3D's: v = 0 at the image's top row), bilinear, wrapping
		float sampleAlpha(const TgaImage& image, float u, float v)
		{
			const int w = int(image.mWidth), h = int(image.mHeight);
			const float x = u * float(w) - 0.5f, y = v * float(h) - 0.5f;
			const float fx = std::floor(x), fy = std::floor(y);
			const float ax = x - fx, ay = y - fy;
			const auto alpha = [&](int column, int row)
			{
				column = ((column % w) + w) % w;
				row = ((row % h) + h) % h;
				return float(image.mPixels[(size_t(h - 1 - row) * size_t(w) + size_t(column)) * 4 + 3]) / 255.0f;
			};
			const int x0 = int(fx), y0 = int(fy);
			const float top = alpha(x0, y0) * (1.0f - ax) + alpha(x0 + 1, y0) * ax;
			const float bottom = alpha(x0, y0 + 1) * (1.0f - ax) + alpha(x0 + 1, y0 + 1) * ax;
			return top * (1.0f - ay) + bottom * ay;
		}
	}

	ShadowShape shadowShape(const Model& model, int mode, int angle, const Vector3& sun)
	{
		ShadowShape shape;
		if (mode == 0)
			return shape;
		const bool alongSun = (mode == 1 || mode == 2 || mode == 3);
		shape.mKind = (mode == 2 || mode == 3) ? 1 : (mode == 5 || mode == 6) ? 4 : (mode == 8 || mode == 9) ? 7 : mode;
		const Vector3 light = alongSun ? sun : Vector3{ 0.0f, 0.0f, 1.0f };
		shape.mSunX = -light[0] / light[2];
		shape.mSunY = -light[1] / light[2];
		// R_RegisterShadow keeps the angle only for the projected modes; the maker turns by it as 30° steps (× π / 6)
		const double radians = double(alongSun ? angle : 0) * 3.141592653589793 / 6.0;
		shape.mCos = float(std::cos(radians));
		shape.mSin = float(std::sin(radians));

		// The box over every face corner, widened to whole units (floor, ceil)
		for (const ModelFace& face : model.mFaces)
		{
			for (uint16 index : face.mVertices)
			{
				if (index >= model.mVertices.size())
					continue;
				const std::array<float, 3> p = project(shape, model.mVertices[index]);
				if (p[0] < shape.mMinX)
					shape.mMinX = std::floor(p[0]);
				if (p[1] < shape.mMinY)
					shape.mMinY = std::floor(p[1]);
				if (shape.mMaxX < p[0])
					shape.mMaxX = std::ceil(p[0]);
				if (shape.mMaxY < p[1])
					shape.mMaxY = std::ceil(p[1]);
			}
		}

		// The size: 2 ^ round(log2 of the box's whole extent) (an extent of 256 or more: 2 ^ 8), halved for the low
		// modes, doubled for the high ones, at most 256 (twice it fits the 512 render target)
		const auto size = [&](float extent)
		{
			const int32 whole = int32(extent);
			const float exponent = (whole < 0x100) ? float(std::log(double(whole)) / std::log(2.0)) : 8.0f;
			const float rounded = exponent + 0.5f;
			const int32 shift = std::isfinite(rounded) ? int32(rounded) : INT32_MIN;	// _ftol's out of range: 0x80000000
			int s = 1 << (shift & 31);
			if (mode == 2 || mode == 5 || mode == 8)
				s /= 2;
			if (mode == 3 || mode == 6 || mode == 9)
				s *= 2;
			while (s * 2 > RENDER_TARGET_SIZE)
				s /= 2;
			return s;
		};
		shape.mWidth = size(shape.mMaxX - shape.mMinX);
		shape.mHeight = size(shape.mMaxY - shape.mMinY);
		return shape;
	}

	std::vector<uint32> renderShadowMap(const Model& model, const ShadowShape& shape, const TgaImage* skin)
	{
		if (shape.mWidth <= 0 || shape.mHeight <= 0)
			return {};
		// The render target's part used: twice the texture's size, white, depth at the far plane
		const int width = shape.mWidth * 2, height = shape.mHeight * 2;
		std::vector<uint8> grey(size_t(width) * size_t(height), 0xff);
		std::vector<float> depth(grey.size(), FAR_DEPTH);
		const float scaleX = float(width) / float(int32(shape.mMaxX - shape.mMinX));
		const float scaleY = float(height) / float(int32(shape.mMaxY - shape.mMinY));
		const float offsetX = -shape.mMinX * scaleX, offsetY = -shape.mMinY * scaleY;
		const bool masked = nullptr != skin && skin->mWidth > 0 && skin->mHeight > 0;

		// Each face black (alpha blended: the target × (1 - the skin's alpha)), culling off, depth tested (≤) and written
		struct Corner { double x, y; float z, u, v; };
		for (const ModelFace& face : model.mFaces)
		{
			std::array<Corner, 3> c;
			bool valid = true;
			for (size_t k = 0; k < 3; ++k)
			{
				const uint16 index = face.mVertices[k], uv = face.mTexCoords[k];
				if (index >= model.mVertices.size())
				{
					valid = false;
					break;
				}
				const std::array<float, 3> p = project(shape, model.mVertices[index]);
				const std::array<float, 2> t = (uv < model.mTexCoords.size()) ? model.mTexCoords[uv] : std::array<float, 2>{};
				c[k] = { double(p[0] * scaleX + offsetX), double(p[1] * scaleY + offsetY), p[2], t[0], t[1] };
			}
			const auto edge = [](const Corner& a, const Corner& b, double x, double y) { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); };
			double area = valid ? edge(c[0], c[1], c[2].x, c[2].y) : 0.0;
			if (area == 0.0)
				continue;
			if (area < 0.0)
			{
				std::swap(c[1], c[2]);
				area = -area;
			}
			// The top-left rule (y down): a top edge runs right, a left edge up
			const auto topLeft = [](const Corner& a, const Corner& b) { return (a.y == b.y && b.x > a.x) || b.y < a.y; };
			const std::array<bool, 3> owns = { topLeft(c[1], c[2]), topLeft(c[2], c[0]), topLeft(c[0], c[1]) };
			const int x0 = std::max(0, int(std::floor(std::min({ c[0].x, c[1].x, c[2].x }))));
			const int x1 = std::min(width - 1, int(std::ceil(std::max({ c[0].x, c[1].x, c[2].x }))));
			const int y0 = std::max(0, int(std::floor(std::min({ c[0].y, c[1].y, c[2].y }))));
			const int y1 = std::min(height - 1, int(std::ceil(std::max({ c[0].y, c[1].y, c[2].y }))));
			for (int y = y0; y <= y1; ++y)
			{
				for (int x = x0; x <= x1; ++x)
				{
					const std::array<double, 3> w = { edge(c[1], c[2], x, y), edge(c[2], c[0], x, y), edge(c[0], c[1], x, y) };
					if ((w[0] < 0.0 || (w[0] == 0.0 && !owns[0])) || (w[1] < 0.0 || (w[1] == 0.0 && !owns[1]))
						|| (w[2] < 0.0 || (w[2] == 0.0 && !owns[2])))
						continue;
					const auto at = [&](float Corner::* field) { return float((w[0] * (c[0].*field) + w[1] * (c[1].*field) + w[2] * (c[2].*field)) / area); };
					const size_t i = size_t(y) * size_t(width) + size_t(x);
					const float z = at(&Corner::z);
					if (!(z <= depth[i]))
						continue;
					depth[i] = z;
					const float alpha = masked ? sampleAlpha(*skin, at(&Corner::u), at(&Corner::v)) : 1.0f;
					grey[i] = uint8(std::lround(float(grey[i]) * (1.0f - alpha)));
				}
			}
		}

		// The grey added over it all (additive, saturating), then each 2 × 2 averaged into a texel
		for (uint8& g : grey)
			g = uint8(std::min(0xff, g + SHADOW_GREY));
		std::vector<uint32> texels(size_t(shape.mWidth) * size_t(shape.mHeight));
		for (int y = 0; y < shape.mHeight; ++y)
		{
			for (int x = 0; x < shape.mWidth; ++x)
			{
				const size_t i = size_t(y * 2) * size_t(width) + size_t(x * 2);
				const uint32 g = (uint32(grey[i]) + grey[i + 1] + grey[i + size_t(width)] + grey[i + size_t(width) + 1] + 2) / 4;
				texels[size_t(y) * size_t(shape.mWidth) + size_t(x)] = 0xff000000u | (g << 16) | (g << 8) | g;
			}
		}
		return texels;
	}

}
