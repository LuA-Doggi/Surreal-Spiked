#include "OpenGLRenderDevice.h"
#include "Window/Window.h"

#include <stdexcept>
#include <limits>
#include <set>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <tuple>
#include <chrono>

#include "Window/SDL2/SDL2Window.h"
#include <SDL2/SDL.h>
#include <iostream>

#ifdef EMSCRIPTEN
constexpr const char* TextureSamplerUniform = "textureSampler";
#else
constexpr const char* TextureSamplerUniform = "texture";
#endif

using TextureCacheKey = std::tuple<uint64_t, TextureFormat, bool>;
std::map<TextureCacheKey, GLuint> texturesCache;
std::set<TextureCacheKey> invalidTextureWarnings;

bool UsesMaskedPixels(const FTextureInfo* texture, uint32_t polyFlags)
{
	if (polyFlags & PF_Translucent)
		return false;
	return (polyFlags & PF_Masked) || (texture && texture->Texture &&
		(texture->Texture->bMasked() || texture->Texture->bTransparent()));
}

void clearTexturesCache() {
	for (auto iter = std::cbegin(texturesCache); iter != std::cend(texturesCache); ++iter) {
		glDeleteTextures(1, &iter->second);
	}
	texturesCache.clear();
}

float Aspect = 0.0f;
float RProjZ = 0.0f;
float RFX2 = 0.0f;
float RFY2 = 0.0f;
mat4 objectToProjection;

GLuint TextureFormatToGL(TextureFormat format)
{
	switch (format)
	{
	// P8 is the Eight-bit Palettized format where the actual texture is 32 bit RGBA
	// but it is stored as indexes of a palette instead, saving on disk space
	case TextureFormat::P8:
		return GL_RGBA32I;

	// Compressed texture formats DXT1/3/5
	// An OpenGL 3.3 capable card should already support these at this point.
	case TextureFormat::BC1:
		return GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
	case TextureFormat::BC2:
		return GL_COMPRESSED_RGBA_S3TC_DXT3_EXT;
	case TextureFormat::BC3:
		return GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;

	case TextureFormat::R1:
		return 0; // No GL equivalent

	case TextureFormat::R8:
		return GL_R8;

	case TextureFormat::R16:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_R16;
#endif
	case TextureFormat::R16_F:
		return GL_R16F;
	case TextureFormat::R16_I:
		return GL_R16I;
	case TextureFormat::R16_S:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_R16_SNORM;
#endif
	case TextureFormat::R16_UI:
		return GL_R16UI;

	case TextureFormat::R32:
	case TextureFormat::R32_I:
	case TextureFormat::R32_S:
		return GL_R32I;
	case TextureFormat::R32_F:
		return GL_R32F;
	case TextureFormat::R32_UI:
		return GL_R32UI;

	case TextureFormat::BGR8:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_BGR;
#endif

	case TextureFormat::RGB16_:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_RGB16;
#endif
	case TextureFormat::RGB16_F:
		return GL_RGB16F;
	case TextureFormat::RGB16_I:
		return GL_RGB16I;
	case TextureFormat::RGB16_S:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_RGB16_SNORM;
#endif
	case TextureFormat::RGB16_UI:
		return GL_RGB16UI;

	case TextureFormat::RGBA8_:
		return GL_RGBA8;
	case TextureFormat::RGBA8_S:
		return GL_RGBA8_SNORM;
	case TextureFormat::RGBA8_I:
		return GL_RGBA8I;
	case TextureFormat::RGBA8_UI:
		return GL_RGBA8UI;

	case TextureFormat::RGB9E5:
		return GL_RGB9_E5;

	case TextureFormat::RGB10A2:
	case TextureFormat::RGB10A2_I:
	case TextureFormat::RGB10A2_LM:
	case TextureFormat::RGB10A2_S:
		return GL_RGB10_A2; // No GL equivalent for the variants???
	case TextureFormat::RGB10A2_UI:
		return GL_RGB10_A2UI;

	case TextureFormat::RGBA16:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_RGBA16;
#endif
	case TextureFormat::RGBA16_S:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_RGBA16_SNORM;
#endif
	case TextureFormat::RGBA16_F:
		return GL_RGBA16F;
	case TextureFormat::RGBA16_UI:
		return GL_RGBA16UI;
	case TextureFormat::RGBA16_I:
		return GL_RGBA16I;

	case TextureFormat::RGBA32:
	case TextureFormat::RGBA32_I:
		return GL_RGBA32I;
	case TextureFormat::RGBA32_F:
		return GL_RGBA32F;
	case TextureFormat::RGBA32_UI:
		return GL_RGBA32UI;

	case TextureFormat::RGBA64_F:
		return 0; // No GL equivalent

	case TextureFormat::ARGB8:
	case TextureFormat::ABGR8:
		return 0; // No GL equivalent

	case TextureFormat::BGRA8_LM:
	case TextureFormat::BGRA8:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_BGRA;
#endif

	case TextureFormat::B5G6R5:
		return 0; // GL has GL_RGB565, which is in different order
	case TextureFormat::R5G6B5:
		return GL_RGB565;

	case TextureFormat::RG16:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_RG16;
#endif
	case TextureFormat::RG16_F:
		return GL_RG16F;
	case TextureFormat::RG16_S:
#ifdef __EMSCRIPTEN__
		return 0;
#else
		return GL_RG16_SNORM;
#endif
	case TextureFormat::RG16_I:
		return GL_RG16I;
	case TextureFormat::RG16_UI:
		return GL_RG16UI;

	case TextureFormat::RG32:
	case TextureFormat::RG32_I:
	case TextureFormat::RG32_S:
		return GL_RG32I;
	case TextureFormat::RG32_F:
		return GL_RG32F;
	case TextureFormat::RG32_UI:
		return GL_RG32UI;

	case TextureFormat::R11G11B10_F:
		return GL_R11F_G11F_B10F;
	}

	return 0;
}

std::vector<FColor> P8_Convert(FTextureInfo *info, size_t mipmapLevel, bool masked)
{
	std::vector<FColor> result;

	UnrealMipmap *mipmap = &info->Mips[mipmapLevel];
	size_t mipmapWidth = mipmap->Width;
	size_t mipmapHeight = mipmap->Height;

	FColor *palette = info->Palette;

	result.resize(mipmapWidth * mipmapHeight);

	if (masked)
	{
		FColor transparent(0, 0, 0, 0);

		for (size_t y = 0; y < mipmapHeight; y++)
		{
			for (size_t x = 0; x < mipmapWidth; x++)
			{
				uint8_t index = mipmap->Data[x + y * mipmapWidth];
				result[x + y * mipmapWidth] = index == 0 ? transparent : palette[index];
			}
		}
	}
	else
	{
		for (size_t y = 0; y < mipmapHeight; y++)
		{
			for (size_t x = 0; x < mipmapWidth; x++)
			{
				uint8_t index = mipmap->Data[x + y * mipmapWidth];
				result[x + y * mipmapWidth] = palette[index];
			}
		}
	}

	return result;
}

OpenGLRenderDevice::OpenGLRenderDevice(GameWindow *InWindow)
{	
	std::cout << "OpenGLRenderDevice::OpenGLRenderDevice(GameWindow* InWindow)" << std::endl;
	Viewport = InWindow;
	framebufferWidth = Viewport->GetPixelWidth();
	framebufferHeight = Viewport->GetPixelHeight();

	Framebuffers.reset(new GLFrameBufferManager(this));
	Shaders.reset(new GLShaderManager());
	auto complexProgram = Shaders->shaders[DrawComplexSurfaceShader]->ProgramID;
	complexVertex = glGetAttribLocation(complexProgram, "vertex");
	complexUV = glGetAttribLocation(complexProgram, "uvIn");
	complexLightmapUV = glGetAttribLocation(complexProgram, "lightmapUVIn");
	complexColor = glGetAttribLocation(complexProgram, "colorIn");
	complexTexture = glGetUniformLocation(complexProgram, TextureSamplerUniform);
	complexLightmap = glGetUniformLocation(complexProgram, "lightmapSampler");
	complexProjection = glGetUniformLocation(complexProgram, "objectToProjectionMatrix");
	complexAlphaTest = glGetUniformLocation(complexProgram, "alphaTest");
	complexHasLightmap = glGetUniformLocation(complexProgram, "hasLightmap");
	complexLightmapMultiplier = glGetUniformLocation(complexProgram, "lightmapMultiplier");
	auto tileProgram = Shaders->shaders[DrawTileShader]->ProgramID;
	tileVertex = glGetAttribLocation(tileProgram, "vertex");
	tileUV = glGetAttribLocation(tileProgram, "uvIn");
	tileTexture = glGetUniformLocation(tileProgram, TextureSamplerUniform);
	tileColor = glGetUniformLocation(tileProgram, "colorModulation");
	tileAlphaTest = glGetUniformLocation(tileProgram, "alphaTest");

	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	initializeAndBindFramebufferTexture();
}

OpenGLRenderDevice::~OpenGLRenderDevice()
{
	clearTexturesCache();
	clearFbo();

	Framebuffers.reset();
	Shaders.reset();
}

void OpenGLRenderDevice::Flush(bool AllowPrecache)
{
	// Flush all OpenGL resources
	std::cout << "OpenGLRenderDevice::Flush(bool AllowPrecache)" << std::endl;

	flushTileBatch();
	flushGouraudBatch();
	clearTexturesCache();
	clearFbo();
	initializeAndBindFramebufferTexture();
}

bool OpenGLRenderDevice::Exec(std::string Cmd, OutputDevice &Ar)
{
	std::cout << "OpenGLRenderDevice::Exec" << std::endl;
	return false;
}

void OpenGLRenderDevice::Lock(vec4 FlashScale, vec4 FlashFog, vec4 ScreenClear)
{
	flushTileBatch();
	flushGouraudBatch();
	const int width = Viewport->GetPixelWidth();
	const int height = Viewport->GetPixelHeight();
	if (width != framebufferWidth || height != framebufferHeight)
	{
		clearFbo();
		framebufferWidth = width;
		framebufferHeight = height;
		initializeAndBindFramebufferTexture();
	}

	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDisable(GL_CULL_FACE);
	frameSurfaceDrawCalls = 0;
	frameTileDrawCalls = 0;
	frameGouraudDrawCalls = 0;
	frameVertices = 0;
	frameTextureUploads = 0;
	
	glClearColor(0.2f, 0.35f, 0.3f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);	
}

bool OpenGLRenderDevice::bindTexture(FTextureInfo *texture, uint32_t polyFlags, int textureUnit) {
	if (!texture)
		throw std::invalid_argument("Cannot upload a null texture");
	const bool masked = UsesMaskedPixels(texture, polyFlags);
	if (!texture->Mips || texture->NumMips <= 0) {
		const auto warningKey = std::make_tuple(texture->CacheID, texture->Format, masked);
		if (invalidTextureWarnings.insert(warningKey).second) {
			const std::string textureName = texture->Texture
				? texture->Texture->uc_Name().ToString()
				: "<unnamed>";
			std::cerr << "OpenGL: skipping texture " << textureName << " because it has no mip data" << std::endl;
		}
		return false;
	}
	const bool floatRGBA = texture->Format == TextureFormat::RGBA32_F;
	if (texture->Format != TextureFormat::P8 && !floatRGBA)
		throw std::runtime_error("The OpenGL renderer supports P8 and RGBA32_F textures only");
	if (texture->Format == TextureFormat::P8 && !texture->Palette)
		throw std::invalid_argument("Cannot upload a P8 texture without a palette");

	const auto cacheKey = std::make_tuple(texture->CacheID, texture->Format, masked);
	auto cachedTexture = texturesCache.find(cacheKey);
	if (cachedTexture == texturesCache.end()) {
		int expectedWidth = texture->Mips[0].Width;
		int expectedHeight = texture->Mips[0].Height;
		const auto& baseMip = texture->Mips[0];
		const size_t baseWidth = baseMip.Width > 0 ? static_cast<size_t>(baseMip.Width) : 0;
		const size_t baseHeight = baseMip.Height > 0 ? static_cast<size_t>(baseMip.Height) : 0;
		const size_t bytesPerPixel = floatRGBA ? sizeof(float) * 4 : sizeof(uint8_t);
		if (baseWidth == 0 || baseHeight == 0 ||
			baseWidth > std::numeric_limits<size_t>::max() / baseHeight ||
			baseWidth * baseHeight > std::numeric_limits<size_t>::max() / bytesPerPixel ||
			baseMip.Data.size() < baseWidth * baseHeight * bytesPerPixel) {
			if (invalidTextureWarnings.insert(cacheKey).second) {
				const std::string textureName = texture->Texture
					? texture->Texture->uc_Name().ToString()
					: "<unnamed>";
				std::cerr << "OpenGL: skipping texture " << textureName
					<< " because its base mip data is incomplete (" << baseMip.Width << "x"
					<< baseMip.Height << ", " << baseMip.Data.size() << " bytes)" << std::endl;
			}
			return false;
		}

		bool completeMipChain = false;
		int expectedMipCount = 1;
		if (!floatRGBA) {
			for (int width = expectedWidth, height = expectedHeight; width > 1 || height > 1; width = std::max(width / 2, 1), height = std::max(height / 2, 1))
				expectedMipCount++;

			completeMipChain = true;
			expectedWidth = baseMip.Width;
			expectedHeight = baseMip.Height;
			for (int level = 0; level < texture->NumMips; level++) {
				const auto& mipmap = texture->Mips[level];
				if (level > 0) {
					expectedWidth = std::max(expectedWidth / 2, 1);
					expectedHeight = std::max(expectedHeight / 2, 1);
				}
				const bool dimensionsValid = mipmap.Width > 0 && mipmap.Height > 0;
				const size_t width = dimensionsValid ? static_cast<size_t>(mipmap.Width) : 0;
				const size_t height = dimensionsValid ? static_cast<size_t>(mipmap.Height) : 0;
				const bool sizeValid = dimensionsValid && width <= std::numeric_limits<size_t>::max() / height &&
					mipmap.Data.size() >= width * height;
				const bool dimensionsExpected = mipmap.Width == expectedWidth && mipmap.Height == expectedHeight;
				if (!sizeValid || !dimensionsExpected) {
					completeMipChain = false;
					if (invalidTextureWarnings.insert(cacheKey).second) {
						const std::string textureName = texture->Texture
							? texture->Texture->uc_Name().ToString()
							: "<unnamed>";
						std::cerr << "OpenGL: incomplete mip chain for texture " << textureName
							<< " at level " << level << " (" << mipmap.Width << "x" << mipmap.Height
							<< ", " << mipmap.Data.size() << " bytes)" << std::endl;
					}
				}
			}
			completeMipChain = completeMipChain && texture->NumMips == expectedMipCount;
		}

		GLuint textureBinding;
		glGenTextures(1, &textureBinding);
		glActiveTexture(GL_TEXTURE0 + textureUnit);
		glBindTexture(GL_TEXTURE_2D, textureBinding);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
			floatRGBA ? GL_LINEAR : GL_NEAREST_MIPMAP_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
			floatRGBA ? GL_LINEAR : GL_NEAREST);
		const GLint wrapMode = floatRGBA ? GL_CLAMP_TO_EDGE : GL_REPEAT;
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);

		if (floatRGBA) {
			std::vector<uint8_t> pixels(baseWidth * baseHeight * 4);
			for (size_t pixel = 0; pixel < baseWidth * baseHeight; pixel++) {
				for (size_t channel = 0; channel < 3; channel++) {
					float value = 0.0f;
					std::memcpy(&value,
						baseMip.Data.data() + pixel * sizeof(float) * 4 + channel * sizeof(float),
						sizeof(float));
					if (!std::isfinite(value))
						value = 0.0f;
					pixels[pixel * 4 + channel] = static_cast<uint8_t>(
						std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
				}
				pixels[pixel * 4 + 3] = 255;
			}
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, baseMip.Width, baseMip.Height,
				0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
		}
		else {
			const int levelsToUpload = completeMipChain ? texture->NumMips : 1;
			for (int level = 0; level < levelsToUpload; level++) {
				const auto& mipmap = texture->Mips[level];
				auto pixels = P8_Convert(texture, level, masked);
				glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA8, mipmap.Width, mipmap.Height,
					0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
			}
			if (!completeMipChain)
				glGenerateMipmap(GL_TEXTURE_2D);
		}
		texturesCache.emplace(cacheKey, textureBinding);
		frameTextureUploads++;
	}
	else {
		glActiveTexture(GL_TEXTURE0 + textureUnit);
		glBindTexture(GL_TEXTURE_2D, cachedTexture->second);
	}
	glActiveTexture(GL_TEXTURE0);
	return true;
}

void OpenGLRenderDevice::setPolyFlags(uint32_t PolyFlags)
{
	if (PolyFlags & PF_Translucent) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
	}
	else if (PolyFlags & PF_Modulated) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
	}
	else if (PolyFlags & PF_Highlighted) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	}
	else {
		glDisable(GL_BLEND);
	}

	const bool occludes = !(PolyFlags & (PF_Translucent | PF_Modulated)) ||
		(PolyFlags & PF_Occlude);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(occludes && !(PolyFlags & PF_SubpixelFont) ? GL_TRUE : GL_FALSE);
	glDisable(GL_CULL_FACE);
}

void OpenGLRenderDevice::flushGouraudBatch()
{
	if (!gouraudBatchActive || gouraudBatchVertices.empty()) {
		gouraudBatchVertices.clear();
		gouraudBatchActive = false;
		return;
	}

	GLuint shaderProgram = Shaders->shaders[DrawComplexSurfaceShader]->ProgramID;
	glUseProgram(shaderProgram);
	setPolyFlags(gouraudBatchPolyFlags);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER,
		sizeof(Vertex) * gouraudBatchVertices.size(),
		gouraudBatchVertices.data(),
		GL_STREAM_DRAW);

	glVertexAttribPointer(complexVertex, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
		(GLvoid *)(offsetof(Vertex, Position)));
	glEnableVertexAttribArray(complexVertex);
	glVertexAttribPointer(complexColor, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
		(GLvoid *)(offsetof(Vertex, Color)));
	glEnableVertexAttribArray(complexColor);
	glVertexAttribPointer(complexUV, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
		(GLvoid *)(offsetof(Vertex, TextureUV)));
	glEnableVertexAttribArray(complexUV);
	glVertexAttribPointer(complexLightmapUV, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
		(GLvoid *)(offsetof(Vertex, LightMapUV)));
	glEnableVertexAttribArray(complexLightmapUV);
	glUniformMatrix4fv(complexProjection, 1, GL_FALSE, (const GLfloat *)&objectToProjection);
	glUniform1i(complexHasLightmap, GL_FALSE);
	glUniform1i(complexLightmap, 1);
	glUniform1f(complexLightmapMultiplier, 1.0f);

	const bool textureReady = bindTexture(&gouraudBatchTexture, gouraudBatchPolyFlags);
	if (textureReady) {
		glUniform1i(complexTexture, 0);
		glUniform1i(complexAlphaTest,
			UsesMaskedPixels(&gouraudBatchTexture, gouraudBatchPolyFlags));
		glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(gouraudBatchVertices.size()));
		frameGouraudDrawCalls++;
		frameVertices += gouraudBatchVertices.size();
	}

	gouraudBatchVertices.clear();
	gouraudBatchActive = false;
}

void OpenGLRenderDevice::flushTileBatch()
{
	if (!tileBatchActive || tileBatchVertices.empty()) {
		tileBatchVertices.clear();
		tileBatchActive = false;
		return;
	}

	if (bindTexture(&tileBatchTexture, tileBatchPolyFlags)) {
		setPolyFlags(tileBatchPolyFlags);
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glViewport(0, 0, framebufferWidth, framebufferHeight);

		GLuint shaderProgram = Shaders->shaders[DrawTileShader]->ProgramID;
		glUseProgram(shaderProgram);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glBufferData(GL_ARRAY_BUFFER,
			sizeof(Vertex) * tileBatchVertices.size(),
			tileBatchVertices.data(),
			GL_STREAM_DRAW);
		glVertexAttribPointer(tileVertex, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
			(GLvoid *)(offsetof(Vertex, Position)));
		glEnableVertexAttribArray(tileVertex);
		glVertexAttribPointer(tileUV, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
			(GLvoid *)(offsetof(Vertex, TextureUV)));
		glEnableVertexAttribArray(tileUV);
		glUniform1i(tileTexture, 0);
		const bool modulated = (tileBatchPolyFlags & PF_Modulated) != 0;
		glUniform4f(tileColor,
			modulated ? 1.0f : tileBatchColor.x,
			modulated ? 1.0f : tileBatchColor.y,
			modulated ? 1.0f : tileBatchColor.z,
			1.0f);
		glUniform1i(tileAlphaTest, UsesMaskedPixels(&tileBatchTexture, tileBatchPolyFlags));
		glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(tileBatchVertices.size()));
		frameTileDrawCalls++;
		frameVertices += tileBatchVertices.size();
	}

	tileBatchVertices.clear();
	tileBatchActive = false;
}

void OpenGLRenderDevice::drawVerticesForTexture(FSurfaceInfo& Surface, std::vector<Vertex> *verticesVector) {

	GLuint shader_program = Shaders->shaders[DrawComplexSurfaceShader]->ProgramID;
	glUseProgram(shader_program);
	setPolyFlags(Surface.PolyFlags);

	Vertex *vertices = verticesVector->data();
	GLsizei verticesSize = sizeof(Vertex) * verticesVector->size();
	
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, verticesSize, vertices, GL_STREAM_DRAW);

	glVertexAttribPointer(complexVertex, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid *)(offsetof(Vertex, Position)));
	glEnableVertexAttribArray(complexVertex);

	glVertexAttribPointer(complexColor, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid *)(offsetof(Vertex, Color)));
	glEnableVertexAttribArray(complexColor);
	glVertexAttribPointer(complexLightmapUV, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid *)(offsetof(Vertex, LightMapUV)));
	glEnableVertexAttribArray(complexLightmapUV);
	glUniformMatrix4fv(complexProjection, 1, GL_FALSE, (const GLfloat *)&objectToProjection);

	glVertexAttribPointer(complexUV, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid *)(offsetof(Vertex, TextureUV)));
	glEnableVertexAttribArray(complexUV);

	if (!bindTexture(Surface.Texture, Surface.PolyFlags))
		return;

	glUniform1i(complexTexture, 0);
	glUniform1i(complexAlphaTest, UsesMaskedPixels(Surface.Texture, Surface.PolyFlags));
	glUniform1i(complexHasLightmap, GL_FALSE);
	glUniform1i(complexLightmap, 1);
	if (Surface.LightMap && Surface.LightMap->Format == TextureFormat::RGBA32_F &&
		bindTexture(Surface.LightMap, 0, 1)) {
		glUniform1i(complexLightmap, 1);
		glUniform1i(complexHasLightmap, GL_TRUE);
		glUniform1f(complexLightmapMultiplier, (Surface.PolyFlags & PF_Modulated) ? 1.0f : 2.0f);
	}

	glDrawArrays(
		GL_TRIANGLE_FAN,
		0,
		verticesVector->size()
	);
	frameSurfaceDrawCalls++;
	frameVertices += verticesVector->size();
}

void OpenGLRenderDevice::Unlock(bool Blit)
{
	flushGouraudBatch();
	flushTileBatch();
	if (Blit)
	{
		drawFramebufferTextureOnScreen();
		SDL_GL_SwapWindow(SDL2Window::currentWindow);
#ifdef EMSCRIPTEN
		using PerfClock = std::chrono::steady_clock;
		static auto reportStart = PerfClock::now();
		static uint64_t frameCount = 0;
		static uint64_t surfaceDrawCalls = 0;
		static uint64_t tileDrawCalls = 0;
		static uint64_t gouraudDrawCalls = 0;
		static uint64_t vertices = 0;
		static uint64_t textureUploads = 0;
		const auto now = PerfClock::now();
		frameCount++;
		surfaceDrawCalls += frameSurfaceDrawCalls;
		tileDrawCalls += frameTileDrawCalls;
		gouraudDrawCalls += frameGouraudDrawCalls;
		vertices += frameVertices;
		textureUploads += frameTextureUploads;
		if (std::chrono::duration<double, std::milli>(now - reportStart).count() >= 2000.0) {
			const double frames = static_cast<double>(frameCount);
			std::cout << "WASM-GL frames=" << frameCount
				<< " surfaces/frame=" << static_cast<double>(surfaceDrawCalls) / frames
				<< " tile_batches/frame=" << static_cast<double>(tileDrawCalls) / frames
				<< " gouraud_batches/frame=" << static_cast<double>(gouraudDrawCalls) / frames
				<< " vertices/frame=" << static_cast<double>(vertices) / frames
				<< " texture_uploads=" << textureUploads
				<< std::endl;
			reportStart = now;
			frameCount = 0;
			surfaceDrawCalls = 0;
			tileDrawCalls = 0;
			gouraudDrawCalls = 0;
			vertices = 0;
			textureUploads = 0;
		}
#endif
#ifdef EMSCRIPTEN
		static bool firstFramePresented = false;
		if (!firstFramePresented)
		{
			std::cout << "First WebGL frame presented" << std::endl;
			firstFramePresented = true;
		}
#endif
	}
}

inline float GetUMult(const FTextureInfo& Info) { return 1.0f / (Info.UScale * Info.USize); }
inline float GetVMult(const FTextureInfo& Info) { return 1.0f / (Info.VScale * Info.VSize); }

void populateVertexBuffer(
	std::vector<Vertex> *verticesVector,
	FTextureInfo& Info,
	const GouraudVertex *Pts, 
	int NumPts
) {
	uint32_t vcount = NumPts;

	float UMult = GetUMult(Info);
	float VMult = GetVMult(Info);

	for (uint32_t i = 0; i < vcount; i++)
	{
		vec3 point = Pts[i].Point;
		float u = Pts[i].UV.s * UMult;
		float v = Pts[i].UV.t * VMult;

		Vertex vertex{};
		vertex.Position[0] = point.x;
		vertex.Position[1] = point.y;
		vertex.Position[2] = point.z;
		vertex.TextureUV[0] = u;
		vertex.TextureUV[1] = v;
		vertex.LightMapUV[0] = 0.0f;
		vertex.LightMapUV[1] = 0.0f;
		vertex.Color[0] = Pts[i].Light.x;
		vertex.Color[1] = Pts[i].Light.y;
		vertex.Color[2] = Pts[i].Light.z;
		vertex.Color[3] = 1.0f;

		verticesVector->push_back(vertex);
	}	
}

void populateVertexVector(
	std::vector<Vertex> *verticesVector,
	FSurfaceFacet &Facet,
	FSurfaceInfo& Surface	
) {
	auto pts = Facet.Vertices;
	uint32_t vcount = Facet.VertexCount;

	float UDot = dot(Facet.MapCoords.XAxis, Facet.MapCoords.Origin);
	float VDot = dot(Facet.MapCoords.YAxis, Facet.MapCoords.Origin);

	float UPan = UDot + Surface.Texture->Pan.x;
	float VPan = VDot + Surface.Texture->Pan.y;
	float UMult = GetUMult(*Surface.Texture);
	float VMult = GetVMult(*Surface.Texture);
	const bool hasLightMap = Surface.LightMap && Surface.LightMap->UScale != 0.0f &&
		Surface.LightMap->VScale != 0.0f && Surface.LightMap->USize > 0 && Surface.LightMap->VSize > 0;
	float LMUPan = 0.0f;
	float LMVPan = 0.0f;
	float LMUMult = 0.0f;
	float LMVMult = 0.0f;
	if (hasLightMap) {
		LMUPan = UDot + Surface.LightMap->Pan.x - 0.5f * Surface.LightMap->UScale;
		LMVPan = VDot + Surface.LightMap->Pan.y - 0.5f * Surface.LightMap->VScale;
		LMUMult = GetUMult(*Surface.LightMap);
		LMVMult = GetVMult(*Surface.LightMap);
	}

	for (uint32_t i = 0; i < vcount; i++)
	{
		vec3 point = pts[i];
		float u = dot(Facet.MapCoords.XAxis, point);
		float v = dot(Facet.MapCoords.YAxis, point);

		Vertex vertex{};
		vertex.Position[0] = point.x;
		vertex.Position[1] = point.y;
		vertex.Position[2] = point.z;
		vertex.TextureUV[0] = (u - UPan) * UMult;
		vertex.TextureUV[1] = (v - VPan) * VMult;
		if (hasLightMap) {
			vertex.LightMapUV[0] = (u - LMUPan) * LMUMult;
			vertex.LightMapUV[1] = (v - LMVPan) * LMVMult;
		}
		vertex.Color[0] = 1.0f;
		vertex.Color[1] = 1.0f;
		vertex.Color[2] = 1.0f;
		vertex.Color[3] = 1.0f;

		verticesVector->push_back(vertex);
	}	
}

void OpenGLRenderDevice::drawComplexSurfaceToTexture(FSurfaceInfo &Surface, FSurfaceFacet &Facet) {
	vertexScratch.clear();
	populateVertexVector(&vertexScratch, Facet, Surface);
	drawVerticesForTexture(Surface, &vertexScratch);
}

void OpenGLRenderDevice::initializeAndBindFramebufferTexture() {
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);

	glGenTextures(1, &fboTexture);
	glBindTexture(GL_TEXTURE_2D, fboTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, framebufferWidth, framebufferHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

	glGenTextures(1, &fboDepthBufferTexture);
	glBindTexture(GL_TEXTURE_2D, fboDepthBufferTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, framebufferWidth, framebufferHeight, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);

	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, fboDepthBufferTexture, 0);	
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTexture, 0);

	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		std::cerr << "Error: Framebuffer is not complete!" << std::endl;
		exit(1);
	}
}

void OpenGLRenderDevice::clearFbo() {
	glDeleteFramebuffers(1, &fbo);
	glDeleteTextures(1, &fboDepthBufferTexture);
	glDeleteTextures(1, &fboTexture);
	fbo = 0;
	fboDepthBufferTexture = 0;
	fboTexture = 0;
}

void OpenGLRenderDevice::drawFramebufferTextureOnScreen() {

	GLuint shader_program = Shaders->shaders[DrawComplexSurfaceShader]->ProgramID;
	glUseProgram(shader_program);

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_BLEND);
	glDisable(GL_CULL_FACE);
	glViewport(0, 0, Viewport->GetPixelWidth(), Viewport->GetPixelHeight());

	Vertex vertices[] = {
		{{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
		{{ 1.0f, -1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
		{{ 1.0f,  1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
		{{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
		{{ 1.0f,  1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}},
		{{-1.0f,  1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}}
	};

	GLsizei verticesSize = sizeof(vertices);

	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	glBufferData(GL_ARRAY_BUFFER, verticesSize, vertices, GL_STATIC_DRAW);

	glVertexAttribPointer(complexVertex, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid *)(offsetof(Vertex, Position)));
	glEnableVertexAttribArray(complexVertex);
	glVertexAttribPointer(complexColor, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid *)(offsetof(Vertex, Color)));
	glEnableVertexAttribArray(complexColor);
	glVertexAttribPointer(complexLightmapUV, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid *)(offsetof(Vertex, LightMapUV)));
	glEnableVertexAttribArray(complexLightmapUV);

	const GLfloat identityMatrix[] = {
		1.0f, 0.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f, 0.0f,
		0.0f, 0.0f, 1.0f, 0.0f,
		0.0f, 0.0f, 0.0f, 1.0f
	};
	glUniformMatrix4fv(complexProjection, 1, GL_FALSE, identityMatrix);
	glUniform1i(complexAlphaTest, GL_FALSE);
	glUniform1i(complexHasLightmap, GL_FALSE);

	glActiveTexture(GL_TEXTURE0);

	glVertexAttribPointer(complexUV, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid *)(offsetof(Vertex, TextureUV)));
	glEnableVertexAttribArray(complexUV);


	glActiveTexture(GL_TEXTURE0);

	glBindTexture(GL_TEXTURE_2D, fboTexture);

	glUniform1i(complexTexture, 0);
	glUniform1i(complexLightmap, 1);

	glDrawArrays(
		GL_TRIANGLES,
		0,
		sizeof(vertices) / sizeof(vertices[0])
	);
}

void OpenGLRenderDevice::DrawComplexSurface(FSceneNode *Frame, FSurfaceInfo &Surface, FSurfaceFacet &Facet)
{
	flushTileBatch();
	flushGouraudBatch();
	drawComplexSurfaceToTexture(Surface, Facet);
}

void OpenGLRenderDevice::DrawGouraudPolygon(
	FSceneNode *Frame, 
	FTextureInfo &Info, 
	const GouraudVertex *Pts, 
	int NumPts, 
	uint32_t PolyFlags
)
{
	flushTileBatch();
	if (NumPts < 3)
		return;

	if (gouraudBatchActive &&
		(gouraudBatchTexture.CacheID != Info.CacheID ||
			gouraudBatchTexture.Texture != Info.Texture ||
			gouraudBatchTexture.Mips != Info.Mips ||
			gouraudBatchTexture.Palette != Info.Palette ||
			gouraudBatchTexture.Format != Info.Format ||
			gouraudBatchTexture.NumMips != Info.NumMips ||
			gouraudBatchTexture.bRealtimeChanged != Info.bRealtimeChanged ||
			gouraudBatchPolyFlags != PolyFlags)) {
		flushGouraudBatch();
	}
	if (!gouraudBatchActive) {
		gouraudBatchTexture = Info;
		gouraudBatchPolyFlags = PolyFlags;
		gouraudBatchActive = true;
	}

	vertexScratch.clear();
	populateVertexBuffer(&vertexScratch, Info, Pts, NumPts);
	for (int i = 1; i < NumPts - 1; i++) {
		gouraudBatchVertices.push_back(vertexScratch[0]);
		gouraudBatchVertices.push_back(vertexScratch[i]);
		gouraudBatchVertices.push_back(vertexScratch[i + 1]);
	}
}

void OpenGLRenderDevice::DrawTile(FSceneNode *Frame, FTextureInfo &Info,
								  float X, float Y, float XL, float YL,
								  float U, float V, float UL, float VL, float Z,
								  vec4 Color, vec4 Fog, uint32_t PolyFlags)
{
	flushGouraudBatch();
	if (!Info.Mips || Info.NumMips <= 0 ||
		Info.Mips[0].Width <= 0 || Info.Mips[0].Height <= 0) {
		bindTexture(&Info, PolyFlags);
		return;
	}

	const bool sameTexture = tileBatchActive &&
		tileBatchTexture.CacheID == Info.CacheID &&
		tileBatchTexture.Texture == Info.Texture &&
		tileBatchTexture.Mips == Info.Mips &&
		tileBatchTexture.Palette == Info.Palette &&
		tileBatchTexture.Format == Info.Format &&
		tileBatchTexture.NumMips == Info.NumMips &&
		tileBatchTexture.bRealtimeChanged == Info.bRealtimeChanged;
	const bool sameColor = (PolyFlags & PF_Modulated) ||
		(tileBatchColor.x == Color.x && tileBatchColor.y == Color.y &&
			tileBatchColor.z == Color.z);
	if (tileBatchActive &&
		(!sameTexture || tileBatchPolyFlags != PolyFlags || !sameColor)) {
		flushTileBatch();
	}
	if (!tileBatchActive) {
		tileBatchTexture = Info;
		tileBatchPolyFlags = PolyFlags;
		tileBatchColor = Color;
		tileBatchActive = true;
	}

	const GLfloat width = static_cast<GLfloat>(Info.Mips[0].Width);
	const GLfloat height = static_cast<GLfloat>(Info.Mips[0].Height);
	const GLfloat u = U / width;
	const GLfloat v = V / height;
	const GLfloat ul = UL / width;
	const GLfloat vl = VL / height;
	const GLfloat ndcX = (X / framebufferWidth) * 2.0f - 1.0f;
	const GLfloat ndcY = (Y / framebufferHeight) * 2.0f - 1.0f;
	const GLfloat ndcXL = (XL / framebufferWidth) * 2.0f;
	const GLfloat ndcYL = (YL / framebufferHeight) * 2.0f;
	const Vertex bottomLeft = {
		{ndcX, ndcY + ndcYL, Z}, {u, v + vl}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}
	};
	const Vertex bottomRight = {
		{ndcX + ndcXL, ndcY + ndcYL, Z}, {u + ul, v + vl}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}
	};
	const Vertex topRight = {
		{ndcX + ndcXL, ndcY, Z}, {u + ul, v}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}
	};
	const Vertex topLeft = {
		{ndcX, ndcY, Z}, {u, v}, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f, 1.0f}
	};
	tileBatchVertices.insert(tileBatchVertices.end(),
		{bottomLeft, bottomRight, topRight, bottomLeft, topRight, topLeft});
}

void OpenGLRenderDevice::Draw3DLine(FSceneNode *Frame, vec4 Color, vec3 P1, vec3 P2)
{
}

void OpenGLRenderDevice::Draw2DLine(FSceneNode *Frame, vec4 Color, vec3 P1, vec3 P2)
{
}

void OpenGLRenderDevice::Draw2DPoint(FSceneNode *Frame, vec4 Color, float X1, float Y1, float X2, float Y2, float Z)
{
}

void OpenGLRenderDevice::ClearZ(FSceneNode *Frame)
{
	flushTileBatch();
	flushGouraudBatch();
	glDepthMask(GL_TRUE);
	glClear(GL_DEPTH_BUFFER_BIT);	
}

void OpenGLRenderDevice::ReadPixels(FColor *Pixels)
{
	flushGouraudBatch();
	// MEMORY LEAK?
	return;
	auto readPixels = Framebuffers->SceneFrameBuffer->ReadPixelData();

	memcpy(Pixels, readPixels.data(), readPixels.size());
}

void OpenGLRenderDevice::EndFlash()
{
	// std::cout << "OpenGLRenderDevice::EndFlash()" << std::endl;
}

void OpenGLRenderDevice::SetSceneNode(FSceneNode *Frame)
{
	flushTileBatch();
	flushGouraudBatch();
	CurrentFrame = Frame;
	Aspect = Frame->FY / Frame->FX;
	RProjZ = (float)std::tan(radians(Frame->FovAngle) * 0.5);
	RFX2 = 2.0f * RProjZ / Frame->FX;
	RFY2 = 2.0f * RProjZ * Aspect / Frame->FY;

	glViewport((float)Frame->XB, (float)Frame->YB, (float)Frame->X, (float)Frame->Y);

	objectToProjection = mat4::frustum(-RProjZ, RProjZ, -Aspect * RProjZ, Aspect * RProjZ, 1.0f, 32768.0f, handedness::left, clipzrange::zero_positive_w);
	objectToProjection = objectToProjection * Frame->WorldToView * Frame->ObjectToWorld;
}

void OpenGLRenderDevice::PrecacheTexture(FTextureInfo &Info, uint32_t PolyFlags)
{
	bindTexture(&Info, PolyFlags);
}

bool OpenGLRenderDevice::SupportsTextureFormat(TextureFormat Format)
{
	return Format == TextureFormat::P8 || Format == TextureFormat::RGBA32_F;
}

void OpenGLRenderDevice::UpdateTextureRect(FTextureInfo &Info, int U, int V, int UL, int VL)
{
}
