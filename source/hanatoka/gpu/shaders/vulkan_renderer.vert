#version 450
#extension GL_GOOGLE_include_directive : require

// The 3D renderer's vertex stage on Vulkan: Direct3D 8's fixed-function vertex processing (one directional light, the
// texture coordinates' sources and transforms, the fog per vertex), as OpenGlRenderer.cpp's VERTEX_SHADER (keep the two
// alike). Direct3D's clip space is Vulkan's but for y (up in Direct3D, down in Vulkan): negated.

#include "renderer_draw.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;			// 0xAARRGGBB read as B8G8R8A8: r, g, b, a
layout(location = 3) in vec2 aTexCoords0;
layout(location = 4) in vec2 aTexCoords1;

layout(location = 0) out vec4 vColor;
layout(location = 1) flat out vec4 vFlatColor;	// (Vulkan's provoking vertex is the first, as Direct3D's)
layout(location = 2) out vec2 vTexCoords0;
layout(location = 3) out vec2 vTexCoords1;
layout(location = 4) out float vFog;
layout(location = 5) out float vDepth;

vec2 stageCoords(int stage, mat4 matrix, vec3 viewPosition, vec3 viewNormal)
{
	int source = uStageCoords[stage * 2];
	vec4 coords;
	if (source == 0)
		coords = vec4(aTexCoords0, 1.0, 0.0);
	else if (source == 1)
		coords = vec4(aTexCoords1, 1.0, 0.0);
	else if (source == 2)
		coords = vec4(viewNormal, 1.0);
	else if (source == 3)
		coords = vec4(viewPosition, 1.0);
	else
	{
		vec3 eye = -normalize(viewPosition);
		coords = vec4(2.0 * dot(viewNormal, eye) * viewNormal - eye, 1.0);
	}
	if (uStageCoords[stage * 2 + 1] != 0)
		coords = matrix * coords;
	return coords.xy;
}

void main()
{
	vec4 color = aColor;
	if (uLighting.x != 0)
	{
		vec4 diffuse = (uLighting.y != 0) ? color : uMaterialDiffuse;
		vec4 ambient = (uLighting.z != 0) ? color : uMaterialAmbient;
		vec4 emissive = (uLighting.w != 0) ? color : uMaterialEmissive;
		vec3 normal = mat3(uNormalMatrix) * aNormal;
		float light = (uLighting.x == 1) ? max(dot(normal, -uLightDirection.xyz), 0.0) : 0.0;
		vec3 lit = emissive.rgb + ambient.rgb * uLightAmbient.rgb + diffuse.rgb * uLightDiffuse.rgb * light;
		color = clamp(vec4(lit, diffuse.a), 0.0, 1.0);
	}
	vColor = color;
	vFlatColor = color;

	vec3 viewPosition = (uWorldView * vec4(aPosition, 1.0)).xyz;
	vec3 viewNormal = mat3(uWorldView) * aNormal;
	if (dot(viewNormal, viewNormal) > 0.0)
		viewNormal = normalize(viewNormal);
	vTexCoords0 = stageCoords(0, uTextureMatrix0, viewPosition, viewNormal);
	vTexCoords1 = stageCoords(1, uTextureMatrix1, viewPosition, viewNormal);

	vec4 position = uWorldViewProjection * vec4(aPosition, 1.0);
	vDepth = position.w;
	vFog = clamp((uFogParameters.z - position.w) / (uFogParameters.z - uFogParameters.y), 0.0, 1.0);
	gl_Position = vec4(position.x, -position.y, position.z, position.w);
	gl_PointSize = 1.0;
}
