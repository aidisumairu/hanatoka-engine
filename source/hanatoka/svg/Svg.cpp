#include "hanatoka/svg/Svg.h"

#include <resvg.h>

#include <algorithm>


namespace hanatoka
{

	namespace
	{
		// A parsed SVG (resvg's tree with default options), freed when it goes
		struct Tree
		{
			resvg_render_tree* mTree = nullptr;

			explicit Tree(std::span<const uint8> svg)
			{
				if (svg.empty())
					return;
				resvg_options* options = resvg_options_create();
				if (resvg_parse_tree_from_data(reinterpret_cast<const char*>(svg.data()), svg.size(), options, &mTree) != RESVG_OK)
					mTree = nullptr;
				resvg_options_destroy(options);
			}
			~Tree()
			{
				if (nullptr != mTree)
					resvg_tree_destroy(mTree);
			}
			Tree(const Tree&) = delete;
			Tree& operator=(const Tree&) = delete;
		};
	}

	std::vector<uint32> rasterizeSvg(std::span<const uint8> svg, int width, int height)
	{
		const Tree tree(svg);
		if (nullptr == tree.mTree)
			return {};
		const resvg_size size = resvg_get_image_size(tree.mTree);
		if (size.width <= 0.0f || size.height <= 0.0f)
			return {};
		const float scale = std::min(float(width) / size.width, float(height) / size.height);
		return rasterizeSvg(svg, width, height, scale, (float(width) - size.width * scale) * 0.5f, (float(height) - size.height * scale) * 0.5f);
	}

	std::vector<uint32> rasterizeSvg(std::span<const uint8> svg, int width, int height, float scale, float x, float y)
	{
		const Tree tree(svg);
		if (nullptr == tree.mTree || width <= 0 || height <= 0)
			return {};
		// resvg draws premultiplied RGBA
		std::vector<uint8> rgba(size_t(width) * size_t(height) * 4, 0);
		resvg_render(tree.mTree, { scale, 0.0f, 0.0f, scale, x, y }, uint32_t(width), uint32_t(height), reinterpret_cast<char*>(rgba.data()));
		std::vector<uint32> pixels(size_t(width) * size_t(height));
		for (size_t i = 0; i < pixels.size(); ++i)
		{
			const uint8* p = &rgba[i * 4];
			const uint32 a = p[3];
			const auto straight = [a](uint32 c) { return (a == 0) ? 0u : std::min((c * 255u + a / 2u) / a, 255u); };
			pixels[i] = (a << 24) | (straight(p[0]) << 16) | (straight(p[1]) << 8) | straight(p[2]);
		}
		return pixels;
	}

	std::optional<std::array<float, 4>> svgBounds(std::span<const uint8> svg)
	{
		const Tree tree(svg);
		resvg_rect box = {};
		if (nullptr == tree.mTree || !resvg_get_object_bbox(tree.mTree, &box))
			return std::nullopt;
		return std::array<float, 4>{ box.x, box.y, box.x + box.width, box.y + box.height };
	}

}
