// The 3D renderer's per-draw values on Vulkan (VulkanRenderer.cpp's DrawUniforms, std140), shared by its two shaders;
// the same values as OpenGlRenderer.cpp's uniforms
layout(set = 0, binding = 0, std140) uniform Draw
{
	mat4 uWorldViewProjection;
	mat4 uWorldView;
	mat4 uNormalMatrix;			// the world matrix's inverse transpose
	mat4 uTextureMatrix0;
	mat4 uTextureMatrix1;
	vec4 uLightDirection;		// xyz
	vec4 uLightDiffuse;
	vec4 uLightAmbient;			// the light's ambient plus the global ambient
	vec4 uMaterialDiffuse;
	vec4 uMaterialAmbient;
	vec4 uMaterialEmissive;
	vec4 uFogParameters;		// mode (0 none, 1 vertex, 2 table), start, end
	vec4 uFogColor;
	vec4 uTextureFactor;
	ivec4 uLighting;			// 0 off, 1 on, 2 on without the light; the material sources (diffuse, ambient, emissive:
								// 0 the material, 1 the vertex colour)
	ivec4 uStageOps;			// colour op, alpha op per stage (Direct3D's numbers; 1 disable)
	ivec4 uStageArgs[2];		// per stage: colour arg 1, arg 2, alpha arg 1, arg 2 (0 diffuse, 1 current, 2 texture, 3 factor)
	ivec4 uStageCoords;			// per stage: the source (0 set 0, 1 set 1, 2 normal, 3 position, 4 reflection), transformed
	ivec4 uPixel;				// the alpha test's compare (Direct3D's, 8 always) and reference 0 … 255, flat shading
};
