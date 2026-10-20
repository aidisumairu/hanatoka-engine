/*
*	The graphics backends (from Hanuka's, a copy that drifts): what presents the game's image in the window, draws the dev
*	UI (Dear ImGui's renderer backend for it) and makes the dev panels' textures.
*
*	  opengl            OpenGL 3.3 core / GLES 3.0
*	  vulkan            Vulkan 1.1
*
*	The Window owns the SDL window and one backend; vulkan falls back to opengl if it can't start (Window::create,
*	setBackend). The 3D renderer the games draw with: getRenderer (Renderer.h; the opengl backend's so far).
*/

#pragma once

#include "hanatoka/core/Types.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

struct SDL_Window;


namespace hanatoka
{
	class Framebuffer;
}

namespace hanatoka::platform
{
	struct Presentation;
}

namespace hanatoka::platform::gpu
{

	class Renderer;

	enum class BackendType : uint8 { OpenGl, Vulkan };
	inline constexpr int BACKEND_COUNT = 2;

	const char* getBackendName(BackendType type);			// "opengl", "vulkan"
	std::optional<BackendType> findBackend(std::string_view name);
	uint64 getWindowFlags(BackendType type);				// SDL_WINDOW_OPENGL / SDL_WINDOW_VULKAN / 0
	std::optional<BackendType> getFallback(BackendType type);	// the next one to try, none after opengl

	// Where the game's image goes in an output of that size (the presentation's scaling and aspect), in pixels from the
	// top-left corner
	struct Rect
	{
		float mX = 0.0f;
		float mY = 0.0f;
		float mWidth = 0.0f;
		float mHeight = 0.0f;
	};
	Rect computeGameRect(int outputWidth, int outputHeight, int imageWidth, int imageHeight, const Presentation& presentation);

	// Changes with each backend destroyed: a texture made by a backend of an older generation is gone
	uint32 getGeneration();

	class GpuBackend
	{
	public:
		virtual ~GpuBackend() = default;

		virtual BackendType getType() const = 0;
		virtual std::string getDescription() const = 0;		// e.g. "OpenGL 4.6 (NVIDIA GeForce ...)"

		// Called before the window is created with getWindowFlags(type) (e.g. the GL context attributes)
		virtual void prepareWindow() {}
		virtual bool create(SDL_Window* window, bool vsync) = 0;		// false (logged) if it can't start
		virtual void destroy() = 0;

		virtual bool setVSync(bool enabled) = 0;
		virtual void getOutputSize(int& width, int& height) const = 0;

		// The game's image: uploaded when it changed; drawGame clears and draws it, then the dev UI, then present
		virtual void upload(const Framebuffer& image) = 0;
		virtual void drawGame(const Presentation& presentation) = 0;
		virtual void present() = 0;
		// What was drawn since drawGame (before present), as 0x00RRGGBB at the output's size (checks, -windowshot)
		virtual bool readOutput(Framebuffer& image) = 0;

		// The 3D renderer; null where the backend has none yet. Once the game has drawn a frame with it, that frame is
		// presented instead of the uploaded image. Its textures go with the backend (getGeneration)
		virtual Renderer* getRenderer()									{ return nullptr; }

		// Drawn over the game's image at its size (alpha in the top byte; on-screen messages); null: none
		virtual void uploadOverlay(const Framebuffer* overlay)			{ (void)overlay; }

		// The GPU's time for a recent pass (uploads, frame pass, presentation, dev UI) in milliseconds; -1: not measured
		// (dev mode's Performance window)
		virtual double getGpuMs() const									{ return -1.0; }

		// Dear ImGui (the SDL3 platform backend and this backend's renderer backend); the ImGui context exists
		virtual bool startImGui() = 0;
		virtual void stopImGui() = 0;
		virtual void newImGuiFrame() = 0;
		virtual void renderImGui() = 0;

		// Dev panel images (nearest filtering), as ImGui texture ids; 0 if it can't
		virtual uint64 createTexture(int width, int height) = 0;
		virtual bool updateTexture(uint64 texture, const Framebuffer& image) = 0;
		virtual void destroyTexture(uint64 texture) = 0;
	};

	// The backend's object (not started); null for a backend this build doesn't have yet
	std::unique_ptr<GpuBackend> createBackend(BackendType type);

	// For the backends' destroy(): a new generation
	void advanceGeneration();

}
