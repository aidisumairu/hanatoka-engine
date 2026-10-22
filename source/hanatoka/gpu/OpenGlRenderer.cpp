/*
*	The 3D renderer on OpenGL (see OpenGlRenderer.h).
*/

#include "hanatoka/gpu/OpenGlRenderer.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <vector>


namespace hanatoka::gpu
{

	using namespace platform::gpu;

	namespace
	{
		// Direct3D 8's fixed-function vertex stage (one directional light) and the pass to OpenGL's clip space
		const char* const VERTEX_SHADER = R"(
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aTexCoords0;
layout(location = 4) in vec2 aTexCoords1;

uniform mat4 uWorldViewProjection;
uniform mat4 uWorldView;
uniform mat4 uNormalMatrix;			// the world matrix's inverse transpose
uniform int uLightingOn;			// 0 off, 1 on, 2 on without the light
uniform vec4 uLightDirection;		// xyz
uniform vec4 uLightDiffuse;
uniform vec4 uLightAmbient;			// the light's ambient plus the global ambient
uniform vec4 uMaterialDiffuse;
uniform vec4 uMaterialAmbient;
uniform vec4 uMaterialEmissive;
uniform int uMaterialSources[3];	// diffuse, ambient, emissive: 0 the material, 1 the vertex colour
uniform vec4 uFogParameters;		// mode (0 none, 1 vertex, 2 table), start, end
uniform int uStageCoords[4];		// per stage: the source (0 set 0, 1 set 1, 2 normal, 3 position, 4 reflection), transformed
uniform mat4 uTextureMatrix0;
uniform mat4 uTextureMatrix1;

out vec4 vColor;
flat out vec4 vFlatColor;
out vec2 vTexCoords0;
out vec2 vTexCoords1;
out float vFog;
out float vDepth;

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
	vec4 color = HANATOKA_VERTEX_COLOR(aColor);
	if (uLightingOn != 0)
	{
		vec4 diffuse = (uMaterialSources[0] != 0) ? color : uMaterialDiffuse;
		vec4 ambient = (uMaterialSources[1] != 0) ? color : uMaterialAmbient;
		vec4 emissive = (uMaterialSources[2] != 0) ? color : uMaterialEmissive;
		vec3 normal = mat3(uNormalMatrix) * aNormal;
		float light = (uLightingOn == 1) ? max(dot(normal, -uLightDirection.xyz), 0.0) : 0.0;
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
	gl_Position = vec4(position.x, -position.y, position.z * 2.0 - position.w, position.w);
}
)";

		// The two texture stages (Direct3D's ops and arguments), the alpha test, the fog
		const char* const FRAGMENT_SHADER = R"(
uniform sampler2D uTexture0;
uniform sampler2D uTexture1;
uniform int uStageOps[4];			// colour op, alpha op per stage (Direct3D's numbers; 1 disable)
uniform int uStageArgs[8];			// colour arg 1, arg 2, alpha arg 1, arg 2 per stage (0 diffuse, 1 current, 2 texture, 3 factor)
uniform vec4 uTextureFactor;
uniform int uAlphaTest[2];			// compare (Direct3D's, 8 always), reference 0 … 255
uniform int uFlatShading;
uniform vec4 uFogParameters;
uniform vec4 uFogColor;

in vec4 vColor;
flat in vec4 vFlatColor;
in vec2 vTexCoords0;
in vec2 vTexCoords1;
in float vFog;
in float vDepth;
out vec4 oColor;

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
	vec4 diffuse = (uFlatShading != 0) ? vFlatColor : vColor;
	vec4 current = diffuse;
	for (int stage = 0; stage < 2; ++stage)
	{
		int colorOp = uStageOps[stage * 2];
		if (colorOp == 1)
			break;
		vec4 texel = (stage == 0) ? texture(uTexture0, vTexCoords0) : texture(uTexture1, vTexCoords1);
		vec4 color = operation(colorOp, argument(uStageArgs[stage * 4], diffuse, current, texel),
			argument(uStageArgs[stage * 4 + 1], diffuse, current, texel), diffuse, texel);
		int alphaOp = uStageOps[stage * 2 + 1];
		float alpha = current.a;
		if (alphaOp != 1)
			alpha = operation(alphaOp, argument(uStageArgs[stage * 4 + 2], diffuse, current, texel),
				argument(uStageArgs[stage * 4 + 3], diffuse, current, texel), diffuse, texel).a;
		current = clamp(vec4(color.rgb, alpha), 0.0, 1.0);
	}
	if (!compare(uAlphaTest[0], floor(current.a * 255.0 + 0.5), float(uAlphaTest[1])))
		discard;
	if (uFogParameters.x > 0.5)
	{
		float fog = (uFogParameters.x > 1.5)
			? clamp((uFogParameters.z - vDepth) / (uFogParameters.z - uFogParameters.y), 0.0, 1.0) : vFog;
		current.rgb = mix(uFogColor.rgb, current.rgb, fog);
	}
	oColor = current;
}
)";

		GLuint compile(GlFunctions& gl, GLenum type, const std::string& source, std::string* outError)
		{
			const GLuint shader = gl.CreateShader(type);
			const GLchar* text = source.c_str();
			gl.ShaderSource(shader, 1, &text, nullptr);
			gl.CompileShader(shader);
			GLint status = 0;
			gl.GetShaderiv(shader, GL_COMPILE_STATUS, &status);
			if (status == 0)
			{
				GLint length = 0;
				gl.GetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
				std::string log(size_t(std::max(length, 1)), '\0');
				gl.GetShaderInfoLog(shader, length, nullptr, log.data());
				*outError = "renderer shader: " + log;
				gl.DeleteShader(shader);
				return 0;
			}
			return shader;
		}

		Matrix multiply(const Matrix& a, const Matrix& b)
		{
			Matrix result = {};
			for (int row = 0; row < 4; ++row)
			{
				for (int column = 0; column < 4; ++column)
				{
					float sum = 0.0f;
					for (int k = 0; k < 4; ++k)
						sum += a[size_t(row * 4 + k)] * b[size_t(k * 4 + column)];
					result[size_t(row * 4 + column)] = sum;
				}
			}
			return result;
		}

		// The upper 3 × 3's inverse transpose, as a 4 × 4 (normals are row vectors times it)
		Matrix normalMatrix(const Matrix& m)
		{
			const auto at = [&m](int row, int column) { return m[size_t(row * 4 + column)]; };
			const float c00 = at(1, 1) * at(2, 2) - at(1, 2) * at(2, 1);
			const float c01 = at(1, 2) * at(2, 0) - at(1, 0) * at(2, 2);
			const float c02 = at(1, 0) * at(2, 1) - at(1, 1) * at(2, 0);
			const float determinant = at(0, 0) * c00 + at(0, 1) * c01 + at(0, 2) * c02;
			if (determinant == 0.0f)
				return IDENTITY_MATRIX;
			const float inverse = 1.0f / determinant;
			// The cofactor matrix over the determinant is the inverse transpose
			Matrix result = IDENTITY_MATRIX;
			result[0] = c00 * inverse;
			result[1] = c01 * inverse;
			result[2] = c02 * inverse;
			result[4] = (at(0, 2) * at(2, 1) - at(0, 1) * at(2, 2)) * inverse;
			result[5] = (at(0, 0) * at(2, 2) - at(0, 2) * at(2, 0)) * inverse;
			result[6] = (at(0, 1) * at(2, 0) - at(0, 0) * at(2, 1)) * inverse;
			result[8] = (at(0, 1) * at(1, 2) - at(0, 2) * at(1, 1)) * inverse;
			result[9] = (at(0, 2) * at(1, 0) - at(0, 0) * at(1, 2)) * inverse;
			result[10] = (at(0, 0) * at(1, 1) - at(0, 1) * at(1, 0)) * inverse;
			return result;
		}

		std::array<float, 4> unpackColor(uint32 argb)
		{
			return { float((argb >> 16) & 0xff) / 255.0f, float((argb >> 8) & 0xff) / 255.0f, float(argb & 0xff) / 255.0f,
				float(argb >> 24) / 255.0f };
		}

		GLenum glBlend(Blend blend)
		{
			switch (blend)
			{
			case Blend::Zero:			return GL_ZERO;
			case Blend::One:			return GL_ONE;
			case Blend::SrcColor:		return GL_SRC_COLOR;
			case Blend::InvSrcColor:	return GL_ONE_MINUS_SRC_COLOR;
			case Blend::SrcAlpha:		return GL_SRC_ALPHA;
			case Blend::InvSrcAlpha:	return GL_ONE_MINUS_SRC_ALPHA;
			case Blend::DestAlpha:		return GL_DST_ALPHA;
			case Blend::InvDestAlpha:	return GL_ONE_MINUS_DST_ALPHA;
			case Blend::DestColor:		return GL_DST_COLOR;
			case Blend::InvDestColor:	return GL_ONE_MINUS_DST_COLOR;
			case Blend::SrcAlphaSat:	return GL_SRC_ALPHA_SATURATE;
			}
			return GL_ONE;
		}

		GLenum glBlendOp(BlendOp op)
		{
			switch (op)
			{
			case BlendOp::Add:			return GL_FUNC_ADD;
			case BlendOp::Subtract:		return GL_FUNC_SUBTRACT;
			case BlendOp::RevSubtract:	return GL_FUNC_REVERSE_SUBTRACT;
			case BlendOp::Min:			return GL_MIN;
			case BlendOp::Max:			return GL_MAX;
			}
			return GL_FUNC_ADD;
		}

		GLenum glPrimitive(Primitive primitive)
		{
			switch (primitive)
			{
			case Primitive::PointList:		return GL_POINTS;
			case Primitive::LineList:		return GL_LINES;
			case Primitive::LineStrip:		return GL_LINE_STRIP;
			case Primitive::TriangleList:	return GL_TRIANGLES;
			case Primitive::TriangleStrip:	return GL_TRIANGLE_STRIP;
			case Primitive::TriangleFan:	return GL_TRIANGLE_FAN;
			}
			return GL_TRIANGLES;
		}

		GLint glAddress(Address address)
		{
			return GLint((address == Address::Clamp) ? GL_CLAMP_TO_EDGE : (address == Address::Mirror) ? GL_MIRRORED_REPEAT : GL_REPEAT);
		}
	}

	bool OpenGlRenderer::create(std::string* outError)
	{
		GlFunctions& gl = mBackend.getGl();
		const bool es = mBackend.isEs();
		mGl = &gl;
		// The vertex colour's bytes (0xAARRGGBB in memory order) to RGBA
		const bool little = (std::endian::native == std::endian::little);
		const std::string header = std::string(es ? "#version 300 es\nprecision highp float;\nprecision highp int;\n" : "#version 330 core\n")
			+ (little ? "#define HANATOKA_VERTEX_COLOR(c) (c).zyxw\n" : "#define HANATOKA_VERTEX_COLOR(c) (c).yzwx\n");
		const GLuint vertex = compile(gl, GL_VERTEX_SHADER, header + VERTEX_SHADER, outError);
		if (0 == vertex)
			return false;
		const GLuint fragment = compile(gl, GL_FRAGMENT_SHADER, header + FRAGMENT_SHADER, outError);
		if (0 == fragment)
		{
			gl.DeleteShader(vertex);
			return false;
		}
		mProgram = gl.CreateProgram();
		gl.AttachShader(mProgram, vertex);
		gl.AttachShader(mProgram, fragment);
		gl.LinkProgram(mProgram);
		gl.DeleteShader(vertex);
		gl.DeleteShader(fragment);
		GLint status = 0;
		gl.GetProgramiv(mProgram, GL_LINK_STATUS, &status);
		if (status == 0)
		{
			GLint length = 0;
			gl.GetProgramiv(mProgram, GL_INFO_LOG_LENGTH, &length);
			std::string log(size_t(std::max(length, 1)), '\0');
			gl.GetProgramInfoLog(mProgram, length, nullptr, log.data());
			*outError = "renderer shader program: " + log;
			destroy();
			return false;
		}
		gl.UseProgram(mProgram);
		gl.Uniform1i(gl.GetUniformLocation(mProgram, "uTexture0"), 0);
		gl.Uniform1i(gl.GetUniformLocation(mProgram, "uTexture1"), 1);
		const auto location = [&](const char* name) { return gl.GetUniformLocation(mProgram, name); };
		mWorldViewProjection = location("uWorldViewProjection");
		mWorldView = location("uWorldView");
		mNormalMatrix = location("uNormalMatrix");
		mLightingOn = location("uLightingOn");
		mLightDirection = location("uLightDirection");
		mLightDiffuse = location("uLightDiffuse");
		mLightAmbient = location("uLightAmbient");
		mMaterialDiffuse = location("uMaterialDiffuse");
		mMaterialAmbient = location("uMaterialAmbient");
		mMaterialEmissive = location("uMaterialEmissive");
		mMaterialSources = location("uMaterialSources");
		mFogParameters = location("uFogParameters");
		mFogColorLocation = location("uFogColor");
		mStageOps = location("uStageOps");
		mStageArgs = location("uStageArgs");
		mStageCoords = location("uStageCoords");
		mTextureMatrix0 = location("uTextureMatrix0");
		mTextureMatrix1 = location("uTextureMatrix1");
		mTextureFactor = location("uTextureFactor");
		mAlphaTest = location("uAlphaTest");
		mFlatShading = location("uFlatShading");

		gl.GenVertexArrays(1, &mVertexArray);
		gl.GenBuffers(1, &mVertexBuffer);
		gl.GenBuffers(1, &mIndexBuffer);
		gl.BindVertexArray(mVertexArray);
		gl.BindBuffer(GL_ARRAY_BUFFER, mVertexBuffer);
		gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, mIndexBuffer);
		const GLsizei stride = sizeof(Vertex);
		gl.VertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, mPosition)));
		gl.VertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, mNormal)));
		gl.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, reinterpret_cast<const void*>(offsetof(Vertex, mColor)));
		gl.VertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, mTexCoords0)));
		gl.VertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offsetof(Vertex, mTexCoords1)));
		for (GLuint i = 0; i < 5; ++i)
			gl.EnableVertexAttribArray(i);
		gl.BindVertexArray(0);
		return true;
	}

	void OpenGlRenderer::destroy()
	{
		if (nullptr == mGl)
			return;
		GlFunctions& gl = *mGl;
		for (const auto& [id, texture] : mTextures)
			gl.DeleteTextures(1, &texture.mName);
		mTextures.clear();
		if (0 != mFramebuffer)
			gl.DeleteFramebuffers(1, &mFramebuffer);
		if (0 != mColor)
			gl.DeleteTextures(1, &mColor);
		if (0 != mDepth)
			gl.DeleteRenderbuffers(1, &mDepth);
		if (0 != mVertexBuffer)
			gl.DeleteBuffers(1, &mVertexBuffer);
		if (0 != mIndexBuffer)
			gl.DeleteBuffers(1, &mIndexBuffer);
		if (0 != mVertexArray)
			gl.DeleteVertexArrays(1, &mVertexArray);
		if (0 != mProgram)
			gl.DeleteProgram(mProgram);
		mBackend.setGameTexture(0, 0, 0);
		mFramebuffer = mColor = mDepth = mVertexBuffer = mIndexBuffer = mVertexArray = mProgram = 0;
		mWidth = mHeight = 0;
		mGl = nullptr;
	}

	TextureId OpenGlRenderer::createTexture(int width, int height, const uint32* pixels, bool mipmaps)
	{
		if (nullptr == mGl || width <= 0 || height <= 0)
			return NO_TEXTURE;
		GlFunctions& gl = *mGl;
		TextureInfo info;
		info.mMipmaps = mipmaps;
		gl.GenTextures(1, &info.mName);
		gl.BindTexture(GL_TEXTURE_2D, info.mName);
		// 0xAARRGGBB: bytes B, G, R, A on little-endian machines, A, R, G, B on big-endian ones
		const bool little = (std::endian::native == std::endian::little);
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GLint(little ? GL_BLUE : GL_GREEN));
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GLint(little ? GL_GREEN : GL_BLUE));
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GLint(little ? GL_RED : GL_ALPHA));
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GLint(little ? GL_ALPHA : GL_RED));
		gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
		gl.TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		if (mipmaps)
			gl.GenerateMipmap(GL_TEXTURE_2D);
		const TextureId id = mNextTexture++;
		mTextures[id] = info;
		return id;
	}

	void OpenGlRenderer::destroyTexture(TextureId texture)
	{
		const auto it = mTextures.find(texture);
		if (it == mTextures.end() || nullptr == mGl)
			return;
		mGl->DeleteTextures(1, &it->second.mName);
		mTextures.erase(it);
	}

	void OpenGlRenderer::beginFrame(int width, int height)
	{
		if (nullptr == mGl || width <= 0 || height <= 0)
			return;
		mBackend.startTiming();		// the 3D pass counted in the GPU time
		GlFunctions& gl = *mGl;
		if (width != mWidth || height != mHeight)
		{
			if (0 == mFramebuffer)
				gl.GenFramebuffers(1, &mFramebuffer);
			if (0 != mColor)
				gl.DeleteTextures(1, &mColor);
			if (0 != mDepth)
				gl.DeleteRenderbuffers(1, &mDepth);
			gl.GenTextures(1, &mColor);
			gl.BindTexture(GL_TEXTURE_2D, mColor);
			gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(GL_LINEAR));
			gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(GL_LINEAR));
			gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(GL_CLAMP_TO_EDGE));
			gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(GL_CLAMP_TO_EDGE));
			gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GLint(GL_ONE));		// presented opaque
			gl.TexImage2D(GL_TEXTURE_2D, 0, GLint(GL_RGBA8), width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
			gl.GenRenderbuffers(1, &mDepth);
			gl.BindRenderbuffer(GL_RENDERBUFFER, mDepth);
			gl.RenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
			gl.BindFramebuffer(GL_FRAMEBUFFER, mFramebuffer);
			gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mColor, 0);
			gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mDepth);
			mWidth = width;
			mHeight = height;
		}
		gl.BindFramebuffer(GL_FRAMEBUFFER, mFramebuffer);
		gl.UseProgram(mProgram);
		gl.BindVertexArray(mVertexArray);
		gl.FrontFace(GL_CCW);
		mInFrame = true;
		setViewport(0, 0, width, height);
	}

	void OpenGlRenderer::setViewport(int x, int y, int width, int height)
	{
		// (the target's rows run as the image's: row 0 the top, so no flip)
		mViewport = { x, y, width, height };
		if (mInFrame)
			mGl->Viewport(x, y, width, height);
	}

	void OpenGlRenderer::clear(bool color, uint32 argb, bool depth)
	{
		if (!mInFrame || (!color && !depth))
			return;
		GlFunctions& gl = *mGl;
		gl.Enable(GL_SCISSOR_TEST);
		gl.Scissor(mViewport[0], mViewport[1], mViewport[2], mViewport[3]);
		const std::array<float, 4> c = unpackColor(argb);
		gl.ClearColor(c[0], c[1], c[2], c[3]);
		gl.DepthMask(GL_TRUE);
		gl.Clear((color ? GL_COLOR_BUFFER_BIT : 0) | (depth ? GL_DEPTH_BUFFER_BIT : 0));
		gl.Disable(GL_SCISSOR_TEST);
	}

	void OpenGlRenderer::setTransform(Transform transform, const Matrix& matrix)
	{
		(transform == Transform::World ? mWorld : transform == Transform::View ? mView : mProjection) = matrix;
	}

	void OpenGlRenderer::setLighting(const Lighting& lighting)
	{
		mLighting = lighting;
	}

	void OpenGlRenderer::setFog(Fog mode, uint32 argb, float start, float end)
	{
		mFogMode = mode;
		mFogColor = argb;
		mFogStart = start;
		mFogEnd = end;
	}

	void OpenGlRenderer::applyStage(int stage, const TextureStage& textureStage)
	{
		GlFunctions& gl = *mGl;
		gl.ActiveTexture(GL_TEXTURE0 + GLenum(stage));
		const auto it = mTextures.find(textureStage.mTexture);
		if (it == mTextures.end())
		{
			gl.BindTexture(GL_TEXTURE_2D, 0);
			return;
		}
		gl.BindTexture(GL_TEXTURE_2D, it->second.mName);
		const GLenum filter = textureStage.mLinear ? GL_LINEAR : GL_NEAREST;
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(filter));
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint((it->second.mMipmaps && textureStage.mLinear) ? GL_LINEAR_MIPMAP_LINEAR : filter));
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, glAddress(textureStage.mAddressU));
		gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, glAddress(textureStage.mAddressV));
	}

	void OpenGlRenderer::applyState(const DrawState& state)
	{
		GlFunctions& gl = *mGl;
		if (state.mDepthTest)
		{
			gl.Enable(GL_DEPTH_TEST);
			gl.DepthFunc(GL_NEVER + GLenum(uint8(state.mDepthFunc) - 1));
		}
		else
			gl.Disable(GL_DEPTH_TEST);
		gl.DepthMask(state.mDepthWrite ? GL_TRUE : GL_FALSE);
		if (state.mDepthBias != 0)
		{
			// shortcut: Direct3D 8's ZBIAS as a polygon offset; its depth steps are the driver's in both
			gl.Enable(GL_POLYGON_OFFSET_FILL);
			gl.PolygonOffset(0.0f, -float(state.mDepthBias));
		}
		else
			gl.Disable(GL_POLYGON_OFFSET_FILL);
		if (state.mBlend)
		{
			gl.Enable(GL_BLEND);
			gl.BlendFunc(glBlend(state.mSrcBlend), glBlend(state.mDestBlend));
			gl.BlendEquation(glBlendOp(state.mBlendOp));
		}
		else
			gl.Disable(GL_BLEND);
		// The screen's winding is OpenGL's window winding reversed (see the header): Direct3D's counter-clockwise
		// culling is OpenGL's clockwise
		if (state.mCull == Cull::None)
			gl.Disable(GL_CULL_FACE);
		else
		{
			gl.Enable(GL_CULL_FACE);
			gl.CullFace((state.mCull == Cull::CounterClockwise) ? GL_BACK : GL_FRONT);
		}

		const Matrix worldView = multiply(mWorld, mView);
		const Matrix worldViewProjection = multiply(worldView, mProjection);
		// Row-vector matrices read by GLSL's column-major mat4 untransposed: matrix * column = row * matrix
		gl.UniformMatrix4fv(mWorldViewProjection, 1, GL_FALSE, worldViewProjection.data());
		gl.UniformMatrix4fv(mWorldView, 1, GL_FALSE, worldView.data());

		if (state.mLighting)
		{
			const Matrix normals = normalMatrix(mWorld);
			gl.UniformMatrix4fv(mNormalMatrix, 1, GL_FALSE, normals.data());
			const std::array<float, 4> global = unpackColor(mLighting.mGlobalAmbient);
			const std::array<float, 3>& d = mLighting.mDirection;
			gl.Uniform1i(mLightingOn, mLighting.mLightOn ? 1 : 2);
			gl.Uniform4f(mLightDirection, d[0], d[1], d[2], 0.0f);
			const auto set = [&gl](GLint at, const std::array<float, 4>& c) { gl.Uniform4f(at, c[0], c[1], c[2], c[3]); };
			set(mLightDiffuse, mLighting.mDiffuse);
			const std::array<float, 4> lightAmbient = { mLighting.mAmbient[0] * (mLighting.mLightOn ? 1.0f : 0.0f) + global[0],
				mLighting.mAmbient[1] * (mLighting.mLightOn ? 1.0f : 0.0f) + global[1],
				mLighting.mAmbient[2] * (mLighting.mLightOn ? 1.0f : 0.0f) + global[2], 1.0f };
			set(mLightAmbient, lightAmbient);
			set(mMaterialDiffuse, mLighting.mMaterialDiffuse);
			set(mMaterialAmbient, mLighting.mMaterialAmbient);
			set(mMaterialEmissive, mLighting.mMaterialEmissive);
			const GLint sources[3] = { GLint(mLighting.mDiffuseSource), GLint(mLighting.mAmbientSource), GLint(mLighting.mEmissiveSource) };
			gl.Uniform1iv(mMaterialSources, 3, sources);
		}
		else
			gl.Uniform1i(mLightingOn, 0);

		const float fogMode = (state.mFog && mFogMode != Fog::None) ? float(uint8(mFogMode)) : 0.0f;
		gl.Uniform4f(mFogParameters, fogMode, mFogStart, mFogEnd, 0.0f);
		const std::array<float, 4> fog = unpackColor(mFogColor);
		gl.Uniform4f(mFogColorLocation, fog[0], fog[1], fog[2], fog[3]);

		GLint ops[4] = {}, args[8] = {}, coords[4] = {};
		for (int stage = 0; stage < TEXTURE_STAGES; ++stage)
		{
			const TextureStage& s = state.mStages[size_t(stage)];
			ops[stage * 2] = GLint(s.mColorOp);
			ops[stage * 2 + 1] = GLint(s.mAlphaOp);
			args[stage * 4] = GLint(s.mColorArg1);
			args[stage * 4 + 1] = GLint(s.mColorArg2);
			args[stage * 4 + 2] = GLint(s.mAlphaArg1);
			args[stage * 4 + 3] = GLint(s.mAlphaArg2);
			coords[stage * 2] = GLint(s.mTexCoords);
			coords[stage * 2 + 1] = s.mTransformed ? 1 : 0;
			applyStage(stage, s);
		}
		gl.ActiveTexture(GL_TEXTURE0);
		gl.Uniform1iv(mStageOps, 4, ops);
		gl.Uniform1iv(mStageArgs, 8, args);
		gl.Uniform1iv(mStageCoords, 4, coords);
		gl.UniformMatrix4fv(mTextureMatrix0, 1, GL_FALSE, state.mStages[0].mTransform.data());
		gl.UniformMatrix4fv(mTextureMatrix1, 1, GL_FALSE, state.mStages[1].mTransform.data());
		const std::array<float, 4> factor = unpackColor(state.mTextureFactor);
		gl.Uniform4f(mTextureFactor, factor[0], factor[1], factor[2], factor[3]);
		const GLint alphaTest[2] = { state.mAlphaTest ? GLint(state.mAlphaFunc) : GLint(Compare::Always), GLint(state.mAlphaRef) };
		gl.Uniform1iv(mAlphaTest, 2, alphaTest);
		gl.Uniform1i(mFlatShading, state.mFlatShading ? 1 : 0);
	}

	void OpenGlRenderer::draw(const DrawState& state, Primitive primitive, const Vertex* vertices, uint32 vertexCount,
		const uint16* indices, uint32 indexCount)
	{
		if (!mInFrame || nullptr == vertices || vertexCount == 0)
			return;
		GlFunctions& gl = *mGl;
		applyState(state);
		gl.BindVertexArray(mVertexArray);
		gl.BindBuffer(GL_ARRAY_BUFFER, mVertexBuffer);
		gl.BufferData(GL_ARRAY_BUFFER, ptrdiff_t(vertexCount * sizeof(Vertex)), vertices, GL_STREAM_DRAW);

		// Flat shading takes a triangle's colour from its first vertex in Direct3D, its last in OpenGL: a list's triangles
		// are rotated (shortcut: strips and fans keep OpenGL's vertex)
		std::vector<uint16> rotated;
		if (state.mFlatShading && primitive == Primitive::TriangleList && (nullptr != indices || vertexCount <= 0x10000))
		{
			const uint32 count = (nullptr != indices) ? indexCount : vertexCount;
			rotated.resize(count - count % 3);
			for (uint32 i = 0; i + 2 < count; i += 3)
			{
				for (uint32 k = 0; k < 3; ++k)
					rotated[i + k] = (nullptr != indices) ? indices[i + (k + 1) % 3] : uint16(i + (k + 1) % 3);
			}
			indices = rotated.data();
			indexCount = uint32(rotated.size());
		}

		if (nullptr != indices)
		{
			gl.BufferData(GL_ELEMENT_ARRAY_BUFFER, ptrdiff_t(indexCount * sizeof(uint16)), indices, GL_STREAM_DRAW);
			gl.DrawElements(glPrimitive(primitive), GLsizei(indexCount), GL_UNSIGNED_SHORT, nullptr);
		}
		else
			gl.DrawArrays(glPrimitive(primitive), 0, GLsizei(vertexCount));
	}

	void OpenGlRenderer::endFrame()
	{
		if (!mInFrame)
			return;
		GlFunctions& gl = *mGl;
		gl.BindVertexArray(0);
		gl.DepthMask(GL_TRUE);
		gl.Disable(GL_DEPTH_TEST);
		gl.Disable(GL_CULL_FACE);
		gl.Disable(GL_BLEND);
		gl.Disable(GL_POLYGON_OFFSET_FILL);
		gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
		mInFrame = false;
		mBackend.setGameTexture(mColor, mWidth, mHeight);
	}

}
