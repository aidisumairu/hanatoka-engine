#version 450
#extension GL_GOOGLE_include_directive : require

// The 3D renderer's pixel stage on Vulkan: the two texture stages (Direct3D's ops and arguments), the alpha test, the
// fog, as OpenGlRenderer.cpp's FRAGMENT_SHADER (keep the two alike)

#include "renderer_draw.glsl"

layout(set = 1, binding = 0) uniform sampler2D uTexture0;
layout(set = 1, binding = 1) uniform sampler2D uTexture1;

layout(location = 0) in vec4 vColor;
layout(location = 1) flat in vec4 vFlatColor;
layout(location = 2) in vec2 vTexCoords0;
layout(location = 3) in vec2 vTexCoords1;
layout(location = 4) in float vFog;
layout(location = 5) in float vDepth;
layout(location = 0) out vec4 oColor;

vec4 argument(int which, vec4 diffuse, vec4 current, vec4 texel)
{
	if (which == 0)
		return diffuse;
	if (which == 1)
		return current;
	if (which == 2)
		return texel;
	return uTextureFactor;
}

vec4 operation(int op, vec4 a, vec4 b, vec4 diffuse, vec4 texel)
{
	if (op == 2) return a;
	if (op == 3) return b;
	if (op == 4) return a * b;
	if (op == 5) return a * b * 2.0;
	if (op == 6) return a * b * 4.0;
	if (op == 7) return a + b;
	if (op == 8) return a + b - 0.5;
	if (op == 9) return (a + b - 0.5) * 2.0;
	if (op == 10) return a - b;
	if (op == 11) return a + b - a * b;
	if (op == 12) return mix(b, a, diffuse.a);
	if (op == 13) return mix(b, a, texel.a);
	if (op == 14) return mix(b, a, uTextureFactor.a);
	return a;
}

bool compare(int function, float value, float reference)
{
	if (function == 1) return false;
	if (function == 2) return value < reference;
	if (function == 3) return value == reference;
	if (function == 4) return value <= reference;
	if (function == 5) return value > reference;
	if (function == 6) return value != reference;
	if (function == 7) return value >= reference;
	return true;
}

void main()
{
	vec4 diffuse = (uPixel.z != 0) ? vFlatColor : vColor;
	vec4 current = diffuse;
	for (int stage = 0; stage < 2; ++stage)
	{
		int colorOp = uStageOps[stage * 2];
		if (colorOp == 1)
			break;
		vec4 texel = (stage == 0) ? texture(uTexture0, vTexCoords0) : texture(uTexture1, vTexCoords1);
		ivec4 args = uStageArgs[stage];
		vec4 color = operation(colorOp, argument(args.x, diffuse, current, texel), argument(args.y, diffuse, current, texel),
			diffuse, texel);
		int alphaOp = uStageOps[stage * 2 + 1];
		float alpha = current.a;
		if (alphaOp != 1)
			alpha = operation(alphaOp, argument(args.z, diffuse, current, texel), argument(args.w, diffuse, current, texel),
				diffuse, texel).a;
		current = clamp(vec4(color.rgb, alpha), 0.0, 1.0);
	}
	if (!compare(uPixel.x, floor(current.a * 255.0 + 0.5), float(uPixel.y)))
		discard;
	if (uFogParameters.x > 0.5)
	{
		float fog = (uFogParameters.x > 1.5)
			? clamp((uFogParameters.z - vDepth) / (uFogParameters.z - uFogParameters.y), 0.0, 1.0) : vFog;
		current.rgb = mix(uFogColor.rgb, current.rgb, fog);
	}
	oColor = current;
}
