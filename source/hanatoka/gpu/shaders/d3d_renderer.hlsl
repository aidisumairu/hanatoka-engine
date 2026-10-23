// The 3D renderer on Direct3D 11 and 12 (D3d11Renderer, D3d12Renderer): Direct3D 8's fixed-function pipeline as one
// shader pair, as vulkan_renderer.vert / .frag (keep the three alike). Compiled at build time with FXC (vs_5_0 VSMain,
// ps_5_0 PSMain; source/hanatoka/gpu/CMakeLists.txt). Direct3D's clip space and provoking vertex (the first, for
// nointerpolation) are the originals'.
//
// Bindings: the draw's values at b0, the two stages' textures at t0 / t1 with their samplers at s0 / s1. With BINDLESS
// (the d3d12 pixel shader's Shader Model 6.6 variant, where the device has it): the textures and samplers taken from the
// heaps by the indices at b1 (root constants).

cbuffer Draw : register(b0)
{
	float4x4 uWorldViewProjection;		// (column-major: the C++ rows read as columns, mul(matrix, v) as the GLSL's matrix * v)
	float4x4 uWorldView;
	float4x4 uNormalMatrix;			// the world matrix's inverse transpose
	float4x4 uTextureMatrix0;
	float4x4 uTextureMatrix1;
	float4 uLightDirection;		// xyz
	float4 uLightDiffuse;
	float4 uLightAmbient;		// the light's ambient plus the global ambient
	float4 uMaterialDiffuse;
	float4 uMaterialAmbient;
	float4 uMaterialEmissive;
	float4 uFogParameters;		// mode (0 none, 1 vertex, 2 table), start, end
	float4 uFogColor;
	float4 uTextureFactor;
	int4 uLighting;				// 0 off, 1 on, 2 on without the light; the material sources (0 the material, 1 the vertex colour)
	int4 uStageOps;				// colour op, alpha op per stage (Direct3D's numbers; 1 disable)
	int4 uStageArgs[2];			// per stage: colour arg 1, arg 2, alpha arg 1, arg 2 (0 diffuse, 1 current, 2 texture, 3 factor)
	int4 uStageCoords;			// per stage: the source (0 set 0, 1 set 1, 2 normal, 3 position, 4 reflection), transformed
	int4 uPixel;				// the alpha test's compare (Direct3D's, 8 always) and reference 0 … 255, flat shading
};

#if defined(BINDLESS)
cbuffer Bindings : register(b1)
{
	uint4 uBindings;			// texture 0, texture 1, sampler 0, sampler 1: their places in the heaps
};
#else
Texture2D uTexture0 : register(t0);
Texture2D uTexture1 : register(t1);
SamplerState uSampler0 : register(s0);
SamplerState uSampler1 : register(s1);
#endif

struct VertexInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
	float4 color : COLOR;			// 0xAARRGGBB read as B8G8R8A8: r, g, b, a
	float2 texCoords0 : TEXCOORD0;
	float2 texCoords1 : TEXCOORD1;
};

struct Varyings
{
	float4 position : SV_Position;
	float4 color : COLOR0;
	nointerpolation float4 flatColor : COLOR1;
	float2 texCoords0 : TEXCOORD0;
	float2 texCoords1 : TEXCOORD1;
	float fog : FOG;
	float depth : DEPTH;
};

float2 stageCoords(int stage, float4x4 m, float3 viewPosition, float3 viewNormal, VertexInput input)
{
	int source = uStageCoords[stage * 2];
	float4 coords;
	if (source == 0)
		coords = float4(input.texCoords0, 1.0, 0.0);
	else if (source == 1)
		coords = float4(input.texCoords1, 1.0, 0.0);
	else if (source == 2)
		coords = float4(viewNormal, 1.0);
	else if (source == 3)
		coords = float4(viewPosition, 1.0);
	else
	{
		float3 eye = -normalize(viewPosition);
		coords = float4(2.0 * dot(viewNormal, eye) * viewNormal - eye, 1.0);
	}
	if (uStageCoords[stage * 2 + 1] != 0)
		coords = mul(m, coords);
	return coords.xy;
}

Varyings VSMain(VertexInput input)
{
	float4 color = input.color;
	if (uLighting.x != 0)
	{
		float4 diffuse = (uLighting.y != 0) ? color : uMaterialDiffuse;
		float4 ambient = (uLighting.z != 0) ? color : uMaterialAmbient;
		float4 emissive = (uLighting.w != 0) ? color : uMaterialEmissive;
		float3 normal = mul((float3x3)uNormalMatrix, input.normal);
		float light = (uLighting.x == 1) ? max(dot(normal, -uLightDirection.xyz), 0.0) : 0.0;
		float3 lit = emissive.rgb + ambient.rgb * uLightAmbient.rgb + diffuse.rgb * uLightDiffuse.rgb * light;
		color = saturate(float4(lit, diffuse.a));
	}
	Varyings output;
	output.color = color;
	output.flatColor = color;

	float3 viewPosition = mul(uWorldView, float4(input.position, 1.0)).xyz;
	float3 viewNormal = mul((float3x3)uWorldView, input.normal);
	if (dot(viewNormal, viewNormal) > 0.0)
		viewNormal = normalize(viewNormal);
	output.texCoords0 = stageCoords(0, uTextureMatrix0, viewPosition, viewNormal, input);
	output.texCoords1 = stageCoords(1, uTextureMatrix1, viewPosition, viewNormal, input);

	float4 position = mul(uWorldViewProjection, float4(input.position, 1.0));
	output.depth = position.w;
	output.fog = saturate((uFogParameters.z - position.w) / (uFogParameters.z - uFogParameters.y));
	output.position = position;
	return output;
}

float4 argument(int which, float4 diffuse, float4 current, float4 texel)
{
	if (which == 0)
		return diffuse;
	if (which == 1)
		return current;
	if (which == 2)
		return texel;
	return uTextureFactor;
}

float4 operation(int op, float4 a, float4 b, float4 diffuse, float4 texel)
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
	if (op == 12) return lerp(b, a, diffuse.a);
	if (op == 13) return lerp(b, a, texel.a);
	if (op == 14) return lerp(b, a, uTextureFactor.a);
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

float4 PSMain(Varyings input) : SV_Target
{
	float4 diffuse = (uPixel.z != 0) ? input.flatColor : input.color;
	float4 current = diffuse;
	// (both stages sampled up front: derivatives outside the branches)
#if defined(BINDLESS)
	Texture2D texture0 = ResourceDescriptorHeap[uBindings.x];
	Texture2D texture1 = ResourceDescriptorHeap[uBindings.y];
	SamplerState sampler0 = SamplerDescriptorHeap[uBindings.z];
	SamplerState sampler1 = SamplerDescriptorHeap[uBindings.w];
	float4 texels[2] = { texture0.Sample(sampler0, input.texCoords0), texture1.Sample(sampler1, input.texCoords1) };
#else
	float4 texels[2] = { uTexture0.Sample(uSampler0, input.texCoords0), uTexture1.Sample(uSampler1, input.texCoords1) };
#endif
	[unroll]
	for (int stage = 0; stage < 2; ++stage)
	{
		int colorOp = uStageOps[stage * 2];
		if (colorOp == 1)
			break;
		float4 texel = texels[stage];
		int4 args = uStageArgs[stage];
		float4 color = operation(colorOp, argument(args.x, diffuse, current, texel), argument(args.y, diffuse, current, texel),
			diffuse, texel);
		int alphaOp = uStageOps[stage * 2 + 1];
		float alpha = current.a;
		if (alphaOp != 1)
			alpha = operation(alphaOp, argument(args.z, diffuse, current, texel), argument(args.w, diffuse, current, texel),
				diffuse, texel).a;
		current = saturate(float4(color.rgb, alpha));
	}
	if (!compare(uPixel.x, floor(current.a * 255.0 + 0.5), float(uPixel.y)))
		discard;
	if (uFogParameters.x > 0.5)
	{
		float fog = (uFogParameters.x > 1.5)
			? saturate((uFogParameters.z - input.depth) / (uFogParameters.z - uFogParameters.y)) : input.fog;
		current.rgb = lerp(uFogColor.rgb, current.rgb, fog);
	}
	return current;
}
